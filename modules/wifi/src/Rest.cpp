// SPDX-License-Identifier: Apache-2.0

#include <wifi/Rest.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include <log/Log.h>
#include <wifi/CaCert.h>

namespace zb {
namespace {

/* One tag per root: the credential store holds a single blob per tag. */
const sec_tag_t kCaTags[] = {4243, 4244, 4245, 4246, 4247, 4248};

void ensureCa()
{
	static bool done = false;

	if (done) {
		return;
	}
	done = true;
	int rc = tls_credential_add(kCaTags[0], TLS_CREDENTIAL_CA_CERTIFICATE,
				    kCaISRGXRootXX1, kCaISRGXRootXX1Len);
	rc |= tls_credential_add(kCaTags[1], TLS_CREDENTIAL_CA_CERTIFICATE,
				 kCaDigiCertXGlobalXRootXG2,
				 kCaDigiCertXGlobalXRootXG2Len);
	rc |= tls_credential_add(kCaTags[2], TLS_CREDENTIAL_CA_CERTIFICATE,
				 kCaGlobalSignXRootR3, kCaGlobalSignXRootR3Len);
	rc |= tls_credential_add(kCaTags[3], TLS_CREDENTIAL_CA_CERTIFICATE,
				 kCaAaaCertSvcs, kCaAaaCertSvcsLen);
	rc |= tls_credential_add(kCaTags[4], TLS_CREDENTIAL_CA_CERTIFICATE,
				 kCaSslComTlsEccRoot2022, kCaSslComTlsEccRoot2022Len);
	rc |= tls_credential_add(kCaTags[5], TLS_CREDENTIAL_CA_CERTIFICATE,
				 kCaGtsRootR4, kCaGtsRootR4Len);
	if (rc != 0) {
		Log::w("wifi", "ca add fail rc=%d", rc);
	}
}

/** @brief Case-insensitive substring search within first n bytes. */
bool ciFind(const char *s, size_t n, const char *needle)
{
	size_t m = strlen(needle);

	if (m == 0 || n < m) {
		return false;
	}
	for (size_t i = 0; i + m <= n; i++) {
		size_t j = 0;

		while (j < m &&
		       (s[i + j] | 0x20) == (needle[j] | 0x20)) {
			j++;
		}
		if (j == m) {
			return true;
		}
	}
	return false;
}

/** @brief Dechunk body into dst (cap includes NUL), returns bytes written. */
size_t dechunk(const char *src, size_t len, char *dst, size_t cap)
{
	size_t pos = 0;
	size_t out = 0;

	while (pos < len && out < cap) {
		char *end = nullptr;
		long sz = strtol(src + pos, &end, 16);

		if (end == src + pos || sz < 0) {
			break;
		}
		const char *eol = strchr(end, '\n');

		if (eol == nullptr) {
			break;
		}
		pos = static_cast<size_t>(eol - src) + 1;
		if (sz == 0) {
			break;
		}
		size_t want = static_cast<size_t>(sz);
		size_t room = cap - out;
		size_t avail = pos < len ? len - pos : 0;
		size_t take = want < room ? want : room;

		if (take > avail) {
			take = avail;
		}
		memcpy(dst + out, src + pos, take);
		out += take;
		pos += want;
		if (pos + 1 < len && src[pos] == '\r' && src[pos + 1] == '\n') {
			pos += 2;
		} else if (pos < len && src[pos] == '\n') {
			pos += 1;
		}
		if (take < want) {
			break;
		}
	}
	return out;
}

} // namespace

int Rest::fetch(const char *url, char *buf, uint16_t *len, uint16_t *code)
{
	if (url == nullptr || buf == nullptr || len == nullptr || code == nullptr) {
		return -EINVAL;
	}
	uint16_t cap = *len;

	if (cap == 0) {
		return -EINVAL;
	}
	*len = 0;
	*code = 0;
	bool tls = false;
	const char *hostPort = nullptr;

	if (strncmp(url, "http://", 7) == 0) {
		hostPort = url + 7;
	} else if (strncmp(url, "https://", 8) == 0) {
		hostPort = url + 8;
		tls = true;
	} else {
		return -ENOTSUP;
	}
	const char *slash = strchr(hostPort, '/');
	char host[64] = {};
	char portStr[8] = {};
	const char *path = "/";

	if (tls) {
		strncpy(portStr, "443", sizeof(portStr) - 1);
	} else {
		strncpy(portStr, "80", sizeof(portStr) - 1);
	}
	if (slash != nullptr) {
		path = slash;
	}
	size_t hpLen = slash != nullptr ? static_cast<size_t>(slash - hostPort)
					: strlen(hostPort);

	if (hpLen == 0 || hpLen >= sizeof(host)) {
		return -EINVAL;
	}
	memcpy(host, hostPort, hpLen);
	host[hpLen] = '\0';
	char *colon = strchr(host, ':');

	if (colon != nullptr) {
		strncpy(portStr, colon + 1, sizeof(portStr) - 1);
		*colon = '\0';
	}
	struct zsock_addrinfo hints = {};
	struct zsock_addrinfo *res = nullptr;

	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	int rc = zsock_getaddrinfo(host, portStr, &hints, &res);

	if (rc != 0 || res == nullptr) {
		return rc != 0 ? rc : -EIO;
	}
	if (tls) {
		ensureCa();
	}
	/* Try every resolved address: a single blackholed edge IP must
	 * not fail the whole fetch (connect includes the TLS handshake). */
	int sock = -1;
	int lastErr = -EIO;

	/* Second round only for timeouts: edge tarpits often pass a
	 * fresh connection seconds later. */
	for (int round = 0; round < 2 && sock < 0; round++) {
	for (struct zsock_addrinfo *ai = res; ai != nullptr && sock < 0;
	     ai = ai->ai_next) {
		if (tls) {
			sock = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TLS_1_2);
			if (sock >= 0) {
				sec_tag_t tags[] = {kCaTags[0], kCaTags[1], kCaTags[2],
						    kCaTags[3], kCaTags[4], kCaTags[5]};

				int rcTag = zsock_setsockopt(sock, ZSOCK_SOL_TLS,
							     ZSOCK_TLS_SEC_TAG_LIST, tags,
							     sizeof(tags));
				int rcHost = 0;

				if (rcTag == 0) {
					rcHost = zsock_setsockopt(sock, ZSOCK_SOL_TLS,
								  ZSOCK_TLS_HOSTNAME, host,
								  strlen(host) + 1);
				}
				if (rcTag != 0 || rcHost != 0) {
					int e = -errno;

					Log::w("wifi", "tls opt fail tag=%d host=%d err=%d",
					       rcTag, rcHost, e);
					zsock_freeaddrinfo(res);
					zsock_close(sock);
					return e;
				}
			}
		} else {
			sock = zsock_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		}
		if (sock < 0) {
			lastErr = -errno;
			continue;
		}
		struct timeval tv = {10, 0};

		(void)zsock_setsockopt(sock, ZSOCK_SOL_SOCKET, ZSOCK_SO_RCVTIMEO, &tv,
				       sizeof(tv));
		(void)zsock_setsockopt(sock, ZSOCK_SOL_SOCKET, ZSOCK_SO_SNDTIMEO, &tv,
				       sizeof(tv));
		rc = zsock_connect(sock, ai->ai_addr, ai->ai_addrlen);
		if (rc != 0) {
			lastErr = -errno;
			Log::w("wifi", "connect try fail err=%d", lastErr);
			zsock_close(sock);
			sock = -1;
		}
	}
		if (sock >= 0 || lastErr != -ETIMEDOUT) {
			break;
		}
	}
	zsock_freeaddrinfo(res);
	if (sock < 0) {
		return lastErr;
	}

	/* HTTP/1.0 + Connection: close: body ends at EOF, no chunked normally. */
	char req[384] = {};
	int rl = snprintf(req, sizeof(req),
			  "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n"
			  "User-Agent: zb\r\n\r\n",
			  path, host);

	if (rl < 0) {
		zsock_close(sock);
		return -EIO;
	}
	if (static_cast<size_t>(rl) >= sizeof(req)) {
		zsock_close(sock);
		return -ENAMETOOLONG;
	}
	size_t sentTotal = 0;

	while (sentTotal < static_cast<size_t>(rl)) {
		ssize_t n = zsock_send(sock, req + sentTotal,
				       static_cast<size_t>(rl) - sentTotal, 0);

		if (n <= 0) {
			int e = -errno;

			zsock_close(sock);
			return e != 0 ? e : -EIO;
		}
		sentTotal += static_cast<size_t>(n);
	}

	uint8_t rb[2048] = {};
	size_t n = 0;
	int recvErr = 0;

	while (n < sizeof(rb) - 1) {
		ssize_t nr = zsock_recv(sock, rb + n, sizeof(rb) - 1 - n, 0);

		if (nr < 0) {
			recvErr = -errno;
			break;
		}
		if (nr == 0) {
			break;
		}
		n += static_cast<size_t>(nr);
	}
	zsock_close(sock);
	rb[n] = '\0';

	if (n == 0) {
		return recvErr != 0 ? recvErr : -EIO;
	}

	const char *rbuf = reinterpret_cast<const char *>(rb);
	int statusCode = 0;

	if (strncmp(rbuf, "HTTP/", 5) == 0) {
		const char *p = rbuf + 5;

		while (*p >= '0' && *p <= '9') {
			p++;
		}
		if (*p == '.') {
			p++;
		}
		while (*p >= '0' && *p <= '9') {
			p++;
		}
		while (*p == ' ' || *p == '\t') {
			p++;
		}
		while (*p >= '0' && *p <= '9') {
			statusCode = statusCode * 10 + (*p - '0');
			p++;
		}
	}
	*code = static_cast<uint16_t>(statusCode);
	const char *hdrEnd = strstr(rbuf, "\r\n\r\n");

	if (hdrEnd == nullptr) {
		return -EPROTO;
	}
	size_t bodyOff = static_cast<size_t>(hdrEnd - rbuf) + 4;
	size_t bodyLen = n > bodyOff ? n - bodyOff : 0;
	size_t room = static_cast<size_t>(cap - 1);
	size_t outLen = 0;

	if (ciFind(rbuf, bodyOff, "chunked")) {
		outLen = dechunk(rbuf + bodyOff, bodyLen, buf, room);
	} else {
		outLen = bodyLen < room ? bodyLen : room;
		memcpy(buf, rbuf + bodyOff, outLen);
	}
	buf[outLen] = '\0';
	*len = static_cast<uint16_t>(outLen);
	Log::i("wifi", "http code=%d recv=%zu body=%u", statusCode, n,
	       static_cast<unsigned>(outLen));
	return 0;
}

} // namespace zb
