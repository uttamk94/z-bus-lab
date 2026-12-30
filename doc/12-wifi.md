# 12 — Wi-Fi module (Phase 5)

Folder: `modules/wifi/` — ESP32-S3 station link + HTTP/HTTPS GET
client. Implemented: STA connect with NVS-saved credentials,
DHCP-IP polling connect detection, reconnect thread, async fetch
jobs, plain-HTTP and TLS-1.2 HTTPS fetches with embedded root CAs.
Control paths: shell `zb wifi …` and BLE Wi-Fi service (chapter 11
UUID family `…f6–f8`). No JSON parsing or store-and-forward yet.

## Classes

- `WifiLink` (`WifiLink.h/.cpp`) — `ISvc`+`ILink`+`IWifi` lifecycle.
  `init()`: load credentials from own raw NVS (central registry ids
  `WifiSsid=3`, `WifiPass=4` in `interfaces/Ids.h`), register the
  net-mgmt event callback. `start()`: worker thread (`wifi`, 8192 B
  stack — TLS handshake runs here), then auto-connect when saved
  credentials exist. Worker consumes `MsgQ<Job>` (connect /
  disconnect / fetch) so shell and BLE callers never block in
  `net_mgmt`/socket calls; fetch results (body ≤511 B, status code,
  error) are published for `resp()`/`httpCode()`/`lastErr()` readers.
  Disconnect-result while `Connected` sets the lost-link flag →
  reconnect with backoff. The worker never holds the state mutex
  across network I/O (only the BLE/shell readers copy under it).
- `Rest` (`Rest.h/.cpp`) — one-shot GET: parse `http(s)://host[:port]/path`,
  `zsock_getaddrinfo`, plain TCP or TLS 1.2 socket; tries **every**
  resolved address and repeats the round once on timeout (Cloudflare
  edges intermittently tarpit a fresh handshake for >10 s;
  `-ETIMEDOUT`/`-116` per attempt). Request buffer is 384 B
  (path + headers); longer URLs fail with `-ENAMETOOLONG` (`-36`)
  instead of a confusing `-EIO` (`-5`). Body is capped by the
  caller buffer (shell/BLE use ~512 B).
  (`IPPROTO_TLS_1_2` + sec-tag list + `ZSOCK_TLS_HOSTNAME`), send a
  minimal HTTP/1.0 request with `Connection: close`, read to EOF
  (10 s socket timeouts), parse the status line with a hand-rolled
  parser (no `sscanf` — stdio scanning cost ~469 KiB of flash with
  iostream), strip headers, dechunk when
  `Transfer-Encoding: chunked` is present, copy the body (truncated
  to the caller's buffer). No redirect following, auth headers,
  POST, or cookie handling. `WifiLink::Job::arg` is 160 B, so longer
  URLs are truncated by `fetch()` before reaching `Rest`.
- `CaCert` (`CaCert.h`, header only) — embedded DER roots, one
  security tag each (4243–4248): ISRG Root X1, DigiCert Global Root
  G2, GlobalSign Root R3, AAA Certificate Services, SSL.com TLS ECC
  Root CA 2022, GTS Root R4. Added lazily on the first HTTPS fetch.
  (GTS Root R4 covers Google Trust Services chains — ipify.org,
  dummyjson.com — whose presented chain cross-signs to the old
  GlobalSign Root CA, *not* GlobalSign R3.)

## Shell + BLE contract

Shell (`modules/shell/src/WifiShell.cpp`, class `WifiCmd`):
`zb wifi connect <ssid> <pass>` · `zb wifi status` ·
`zb wifi fetch <url>` (waits up to 60 s for the fetch job, then
prints status + body) · `zb wifi disconnect` · `zb wifi forget`
(erases NVS credentials, then disconnects).

BLE Wi-Fi service (`modules/ble/src/WifiSvc.cpp`): CTRL write ops —
`0`=connect `{ssid,pass}`, `1`=fetch `{url}`, `2`=disconnect,
`3`=forget; STATUS read returns
`state=<s> ip=<ipv4> err=<n> http=<code> len=<n>`.

## Config (Kconfig + prj.conf)

`APP_WIFI` selects `NETWORKING`, `NET_IPV4`, `NET_TCP/UDP`,
`NET_DHCPV4`, `NET_SOCKETS`, `DNS_RESOLVER`, `WIFI`, `WIFI_ESP32`.
Pinned in `prj.conf`: `CONFIG_ESP32_WIFI_STA_AUTO_DHCPV4=y`,
sockets/TLS buffer sizing (`NET_BUF_*=32`, packet counts 10 — DRAM
was ~92% before trimming), `NET_SOCKETS_SOCKOPT_TLS=y`,
`MBEDTLS_HEAP_SIZE=60000`, `MBEDTLS_SSL_MAX_CONTENT_LEN=4096`,
`NET_SOCKETS_TLS_MAX_CREDENTIALS=8`,
`TLS_MAX_CREDENTIALS_NUMBER=8`, cipher suites
`ECDHE_RSA_WITH_AES_128_CBC_SHA256` +
`ECDHE_ECDSA_WITH_AES_128_GCM_SHA256`, plus the TLS bring-up symbols
in the lesson list below.

## Networking / REST library choice

- **Not libcurl.** Curl is a large multi-protocol transfer engine
  (HTTP/1.1 persistent, HTTP/2/3, redirects, auth, cookies, proxies,
  streaming, dynamic allocation) and is not part of Zephyr's built-in
  networking stack. It would add a large dependency on top of the TLS
  backend and blow the flash/DRAM budget.
- **Use Zephyr's native stack:** `CONFIG_NETWORKING` + `zsock_*`
  sockets + Zephyr TLS sockets (`IPPROTO_TLS_1_2`, `tls_credential_add`)
  over mbedTLS. This is the stack Zephyr's ESP32 Wi-Fi driver, DHCP,
  DNS, and credential store integrate with; mixing another stack is
  not worth it.
- **HTTP layer rule:** keep the minimal custom `Rest` while the need
  is simple one-shot GETs (as now). Switch to Zephyr's built-in
  `http_client` (`CONFIG_HTTP_CLIENT`) if POST/auth/custom headers/
  redirects/streaming become requirements — it sits on the same
  sockets/TLS stack. Note our earlier `http_client_req` trial returned
  transport errors against servers raw sockets reached, and it costs
  more flash, so re-test if revisited.
- **JSON is a separate layer:** use Zephyr's lightweight
  `zephyr/data/json.h` (descriptor parser) or `jsmn` for tight flash;
  `cJSON` if convenience/heap is acceptable. Do not add a full C++
  framework (cpp-httplib, Mongoose, CivetWeb) on the MCU.
- On a Linux gateway/MPU, libcurl is the right tool; on this MCU
  firmware it is not.

## TLS/STA lessons (each cost a debug cycle)

1. **No connect-result event with AUTO_DHCPV4.** The ESP32 driver
   starts DHCP itself and never raises
   `NET_EVENT_WIFI_CONNECT_RESULT`; waiting on that event times out
   forever. `doConnect` instead polls `net_if_ipv4_get_global_addr`
   on a deadline (90 s for a fresh connect, 30 s per reconnect
   attempt) and treats `-EALREADY` (re-connect while
   associating/associated) as proceed-to-poll, not failure. It also
   re-issues the connect request every 10 s: the driver gives up
   associating after its own 30 s timeout, so a passive poll alone
   burns the whole budget with nobody retrying (boot auto-connect
   then almost always ended in `connect ip timeout -116`).
2. **ClientHello needs SNI + supported_groups.**
   `CONFIG_MBEDTLS_SERVER_NAME_INDICATION=y` plus legacy ECP curves
   (`MBEDTLS_ECP_C/ECDH_C/ECDSA_C`, `ECP_DP_SECP256R1_ENABLED`) —
   without them the hello carries neither extension and modern
   servers (Cloudflare, DigiCert) answer fatal `handshake_failure`
   (alert 40) right after the hello. Verified by capturing the raw
   ClientHello on a one-shot TCP listener.
3. **Record size.** Cloudflare sends the Certificate record as one
   3679 B record and ignores `max_fragment_length`;
   `MBEDTLS_SSL_MAX_CONTENT_LEN=2048` fails with `-0x7100`
   ("requesting more data than fits"). Use 4096.
4. **P-384 certs in chain.** The SSL.com cross-signed root key is
   secp384r1; parsing it needs `MBEDTLS_ECP_DP_SECP384R1_ENABLED=y`.
   Enabling a second legacy curve while the p256-m PSA driver is on
   trips `check_config.h` partial-acceleration rejection — fixed by
   `CONFIG_MBEDTLS_PSA_P256M_DRIVER_ENABLED=n` (software ECP for
   both curves via the PSA builtin fallback).
5. **One CA blob per security tag.** The volatile credential store
   (`tls_credentials.c`) returns `-EEXIST` for a second credential
   with the same (tag, type) — all-roots-under-one-tag silently
   keeps only the first root. Use distinct tags per root and list
   them all in `ZSOCK_TLS_SEC_TAG_LIST`; capacity is
   `CONFIG_TLS_MAX_CREDENTIALS_NUMBER` (default 4, raised to 8).
6. **Root signature algorithms must be in the OID table.**
   AAA Certificate Services is SHA1-RSA-signed and the SSL.com
   ECC root is ECDSA-SHA384-signed; `tls_check_cert` then fails
   `-EINVAL` (`UNKNOWN_SIG_ALG + OID_NOT_FOUND`, `-0x262e`) unless
   `CONFIG_PSA_WANT_ALG_SHA_1=y` and
   `CONFIG_PSA_WANT_ALG_SHA_384=y` compile those OID entries in.

## Verification (hardware)

- `zb wifi connect Disconnet qwerfdsa` → `connected ip=192.168.31.85`.
  Boot auto-connect to this AP needed the periodic re-issue in
  lesson 1 (several 10 s retries); with it, a fresh boot connects
  unaided within ~35 s.
- `zb wifi fetch http://192.168.31.169:8000/hello.html` (host server
  on the same LAN) → `http=200 len=16`, body `hello-wifi-12345`.
  (Fetch the host's LAN address, not the device's own .85 —
  connection-refused `-111` otherwise.)
- `zb wifi fetch https://example.org/` → `http=200`, Example Domain
  body (truncated to the 511 B response buffer).
- `zb wifi fetch https://ipify.org` → `http=302` err=0 (after GTS
  Root R4 was added; before that `-113` NOT_TRUSTED).
- `zb wifi fetch https://dummyjson.com` and `/products/1` →
  `http=200` err=0 (first resolved address often `-116` timeouts;
  succeeds on a later address/round — see Rest bullet above).
- `zb wifi fetch` Open-Meteo long forecast URL (~140 char query) →
  `http=200` err=0 (was `-5` EIO with the old 160 B request buffer).
- BLE Wi-Fi service from a Linux bleak central: STATUS read,
  CTRL op=1 HTTP fetch (`len=16`), op=1 HTTPS fetch (`len=511`),
  op=0 connect (stays `connected err=0`).

Image with BLE+Wi-Fi+TLS: FLASH 980,280 B, DRAM 338,872 B (84.9%).
(Down from 1,449,016 B before removing the `std::cout` boot print
from `App.cpp` — iostream + locale facets cost ~469 KiB; the same
text now goes through `Log::i`. Don't reintroduce `<iostream>`.)
