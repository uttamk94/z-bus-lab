// SPDX-License-Identifier: Apache-2.0

#include <wifi/WifiLink.h>

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/net_event.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/wifi_mgmt.h>

#include <interfaces/Ids.h>
#include <log/Log.h>
#include <storage/Nvs.h>

namespace zb {

WifiLink *WifiLink::inst_ = nullptr;

WifiLink::WifiLink(Nvs *nvs) : nvs_(nvs)
{
	k_sem_init(&connSem_, 0, 1);
}

int WifiLink::init()
{
	inst_ = this;
	loadCreds();
	net_mgmt_init_event_callback(&mgmtCb_, onMgmt,
				     NET_EVENT_WIFI_CONNECT_RESULT |
				     NET_EVENT_WIFI_DISCONNECT_RESULT |
				     NET_EVENT_IPV4_ADDR_ADD);
	net_mgmt_add_event_callback(&mgmtCb_);
	state_.store(WifiState::Idle);
	Log::i("wifi", "init %s", ssid_[0] != '\0' ? "creds saved" : "no creds");
	return 0;
}

int WifiLink::start()
{
	if (started_) {
		return 0;
	}
	started_ = true;
	run_.store(true);
	// Worker runs connect + HTTP/TLS fetches; TLS handshake needs stack.
	int rc = thr_.start(loop, this, 8192, 6, "wifi");

	if (rc != 0) {
		run_.store(false);
		return rc;
	}
	if (ssid_[0] != '\0') {
		(void)connect(ssid_, pass_);
	}
	return 0;
}

void WifiLink::stop()
{
	run_.store(false);
	thr_.join();
}

bool WifiLink::up()
{
	return state_.load() == WifiState::Connected;
}

int WifiLink::send(const uint8_t *data, uint16_t len)
{
	(void)data;
	(void)len;
	return -ENOTSUP;
}

int WifiLink::connect(const char *ssid, const char *pass)
{
	if (ssid == nullptr || ssid[0] == '\0') {
		return -EINVAL;
	}
	Job job{};

	job.op = OP_CONNECT;
	strncpy(job.ssid, ssid, sizeof(job.ssid) - 1);
	strncpy(job.pass, pass != nullptr ? pass : "", sizeof(job.pass) - 1);
	state_.store(WifiState::Connecting);
	return post(job);
}

int WifiLink::disconnect()
{
	Job job{};

	job.op = OP_DISCONNECT;
	return post(job);
}

int WifiLink::forget()
{
	Lock lk(m_);

	memset(ssid_, 0, sizeof(ssid_));
	memset(pass_, 0, sizeof(pass_));
	if (nvs_ != nullptr && nvs_->ok()) {
		(void)nvs_->del(static_cast<uint16_t>(Id::WifiSsid));
		(void)nvs_->del(static_cast<uint16_t>(Id::WifiPass));
	}
	return disconnect();
}

int WifiLink::fetch(const char *url)
{
	if (url == nullptr || url[0] == '\0') {
		return -EINVAL;
	}
	if (state_.load() != WifiState::Connected) {
		return -ENOTCONN;
	}
	Job job{};

	job.op = OP_FETCH;
	strncpy(job.arg, url, sizeof(job.arg) - 1);
	return post(job);
}

WifiState WifiLink::state() const
{
	return state_.load();
}

int WifiLink::lastErr() const
{
	return err_.load();
}

uint16_t WifiLink::httpCode() const
{
	return httpCode_.load();
}

uint32_t WifiLink::fetchSeq() const
{
	return fetchSeq_.load();
}

int WifiLink::resp(char *buf, uint16_t len, uint16_t *outLen) const
{
	if (outLen == nullptr) {
		return -EINVAL;
	}
	Lock lk(m_);
	*outLen = respLen_;
	if (buf != nullptr && len > 0) {
		uint16_t n = respLen_ < len ? respLen_ : len;

		memcpy(buf, respBuf_, n);
		if (n < len) {
			buf[n] = '\0';
		}
	}
	return 0;
}

void WifiLink::ip(char *buf, uint16_t len) const
{
	if (buf == nullptr || len == 0) {
		return;
	}
	Lock lk(m_);
	strncpy(buf, ip_, len - 1);
	buf[len - 1] = '\0';
}

int WifiLink::post(const Job &job)
{
	return jobs_.put(job) ? 0 : -ENOSPC;
}

void WifiLink::saveCreds(const char *ssid, const char *pass)
{
	{
		Lock lk(m_);

		memset(ssid_, 0, sizeof(ssid_));
		memset(pass_, 0, sizeof(pass_));
		strncpy(ssid_, ssid, sizeof(ssid_) - 1);
		strncpy(pass_, pass, sizeof(pass_) - 1);
	}
	if (nvs_ != nullptr && nvs_->ok()) {
		(void)nvs_->put(static_cast<uint16_t>(Id::WifiSsid), ssid_,
				static_cast<uint16_t>(strlen(ssid_)));
		(void)nvs_->put(static_cast<uint16_t>(Id::WifiPass), pass_,
				static_cast<uint16_t>(strlen(pass_)));
	}
}

void WifiLink::loadCreds()
{
	if (nvs_ == nullptr || !nvs_->ok()) {
		return;
	}
	uint16_t len = sizeof(ssid_) - 1;

	if (nvs_->get(static_cast<uint16_t>(Id::WifiSsid), ssid_, &len) == 0 &&
	    len < sizeof(ssid_)) {
		ssid_[len] = '\0';
	}
	len = sizeof(pass_) - 1;
	if (nvs_->get(static_cast<uint16_t>(Id::WifiPass), pass_, &len) == 0 &&
	    len < sizeof(pass_)) {
		pass_[len] = '\0';
	}
}

void WifiLink::nap(uint32_t ms)
{
	for (uint32_t t = 0; t < ms && run_.load(); t += 100) {
		k_msleep(100);
	}
}

int WifiLink::doConnect(const char *ssid, const char *pass, uint32_t timeoutMs)
{
	struct net_if *iface = net_if_get_first_wifi();

	if (iface == nullptr) {
		return -ENODEV;
	}
	struct wifi_connect_req_params params = {};

	params.ssid = reinterpret_cast<const uint8_t *>(ssid);
	params.ssid_length = static_cast<uint8_t>(strlen(ssid));
	params.psk = reinterpret_cast<const uint8_t *>(pass);
	params.psk_length = static_cast<uint8_t>(strlen(pass));
	params.band = WIFI_FREQ_BAND_2_4_GHZ;
	params.channel = WIFI_CHANNEL_ANY;
	params.security = params.psk_length > 0 ? WIFI_SECURITY_TYPE_PSK
						 : WIFI_SECURITY_TYPE_NONE;
	params.mfp = WIFI_MFP_OPTIONAL;
	params.timeout = 30;
	k_sem_reset(&connSem_);
	int rc = net_mgmt(NET_REQUEST_WIFI_CONNECT, iface, &params, sizeof(params));

	Log::i("wifi", "connect req rc=%d ssid=%s", rc, ssid);
	// -EALREADY: association in progress (or done); fall through to the
	// IPv4 poll below instead of failing and clobbering state to Failed.
	if (rc != 0 && rc != -EALREADY) {
		return rc;
	}
	auto gotIp = [&]() -> bool {
		struct net_in_addr *addr =
			net_if_ipv4_get_global_addr(iface, NET_ADDR_PREFERRED);

		if (addr == nullptr) {
			return false;
		}
		char buf[16] = {};

		(void)zsock_inet_ntop(AF_INET, addr, buf, sizeof(buf));
		{
			Lock lk(m_);
			strncpy(ip_, buf, sizeof(ip_) - 1);
			ip_[sizeof(ip_) - 1] = '\0';
		}
		state_.store(WifiState::Connected);
		Log::i("wifi", "connected ip=%s", buf);
		return true;
	};

	// ESP32 driver with AUTO_DHCPV4 raises no connect-result event and
	// gives up associating after params.timeout; poll for the DHCP
	// IPv4 address on a deadline and re-issue the connect request
	// periodically (events only wake the wait via connSem_).
	int64_t deadline = k_uptime_get() + static_cast<int64_t>(timeoutMs);
	int64_t lastTry = k_uptime_get();

	while (k_uptime_get() < deadline) {
		if (gotIp()) {
			return 0;
		}
		int64_t now = k_uptime_get();

		if (now - lastTry >= 10000) {
			lastTry = now;
			rc = net_mgmt(NET_REQUEST_WIFI_CONNECT, iface, &params,
				      sizeof(params));
			if (rc == 0 || rc == -EALREADY) {
				Log::i("wifi", "connect retry rc=%d", rc);
			} else {
				Log::w("wifi", "connect retry fail rc=%d", rc);
			}
			k_sem_reset(&connSem_);
		}
		(void)k_sem_take(&connSem_, K_MSEC(200));
	}
	if (gotIp()) {
		return 0;
	}
	Log::w("wifi", "connect ip timeout");
	return -ETIMEDOUT;
}

void WifiLink::doDisconnect()
{
	struct net_if *iface = net_if_get_first_wifi();

	state_.store(WifiState::Idle);
	{
		Lock lk(m_);
		ip_[0] = '\0';
	}
	if (iface != nullptr) {
		(void)net_mgmt(NET_REQUEST_WIFI_DISCONNECT, iface, nullptr, 0);
	}
}

void WifiLink::reconnect()
{
	for (int i = 0; i < 3 && run_.load(); i++) {
		nap(static_cast<uint32_t>(2000 << i));
		if (!run_.load()) {
			return;
		}
		int rc = doConnect(ssid_, pass_, 30000);

		err_.store(rc);
		if (rc == 0) {
			Log::i("wifi", "reconnected");
			return;
		}
	}
	state_.store(WifiState::Failed);
	Log::w("wifi", "reconnect failed");
}

void WifiLink::onMgmt(struct net_mgmt_event_callback *cb, uint64_t event,
		      struct net_if *iface)
{
	(void)cb;
	(void)iface;
	if (inst_ == nullptr) {
		return;
	}
	if (event == NET_EVENT_WIFI_DISCONNECT_RESULT &&
	    inst_->state_.load() == WifiState::Connected) {
		inst_->lost_.store(true);
	}
	if (event == NET_EVENT_WIFI_CONNECT_RESULT ||
	    event == NET_EVENT_WIFI_DISCONNECT_RESULT ||
	    event == NET_EVENT_IPV4_ADDR_ADD) {
		k_sem_give(&inst_->connSem_);
	}
}

void WifiLink::loop(void *arg)
{
	auto *self = static_cast<WifiLink *>(arg);

	while (self->run_.load()) {
		Job job{};

		if (self->jobs_.get(job, 100)) {
			if (job.op == OP_CONNECT) {
				self->saveCreds(job.ssid, job.pass);
				int rc = self->doConnect(job.ssid, job.pass, 90000);

				self->err_.store(rc);
				self->state_.store(rc == 0 ? WifiState::Connected
							    : WifiState::Failed);
				Log::i("wifi", "connect %s err=%d", rc == 0 ? "ok" : "fail", rc);
			} else if (job.op == OP_DISCONNECT) {
				self->doDisconnect();
			} else if (job.op == OP_FETCH) {
				if (self->state_.load() == WifiState::Connected) {
					// Worker is the sole writer of respBuf_;
					// never hold m_ across blocking network I/O.
					uint16_t len = sizeof(self->respBuf_);
					uint16_t code = 0;
					int rc = self->rest_.fetch(job.arg, self->respBuf_,
								   &len, &code);

					{
						Lock lk(self->m_);

						self->respLen_ = len;
					}
					self->httpCode_.store(code);
					self->err_.store(rc);
					Log::i("wifi", "fetch code=%u len=%u err=%d", code, len,
					       rc);
				} else {
					self->err_.store(-ENOTCONN);
				}
				self->fetchSeq_.fetch_add(1);
			}
			continue;
		}
		if (self->lost_.exchange(false) &&
		    self->state_.load() == WifiState::Connected) {
			self->state_.store(WifiState::Connecting);
			{
				Lock lk(self->m_);
				self->ip_[0] = '\0';
			}
			Log::w("wifi", "link lost, reconnecting");
			self->reconnect();
		}
	}
}

} // namespace zb
