// SPDX-License-Identifier: Apache-2.0

#include <ble/WifiSvc.h>

#include <stdio.h>
#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/uuid.h>

#include <log/Log.h>

#define ZB_SVC_UUID_W BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef6)
#define ZB_WCTRL_UUID BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef7)
#define ZB_WSTAT_UUID BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef8)

BT_GATT_SERVICE_DEFINE(wifiSvc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(ZB_SVC_UUID_W)),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(ZB_WCTRL_UUID),
			       BT_GATT_CHRC_WRITE,
			       BT_GATT_PERM_WRITE,
			       nullptr, zb::WifiSvc::ctrlWrite, nullptr),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(ZB_WSTAT_UUID),
			       BT_GATT_CHRC_READ,
			       BT_GATT_PERM_READ,
			       zb::WifiSvc::statRead, nullptr, nullptr),
);

namespace zb {
namespace {

const char *stateName(WifiState s)
{
	switch (s) {
	case WifiState::Off:
		return "off";
	case WifiState::Idle:
		return "idle";
	case WifiState::Connecting:
		return "connecting";
	case WifiState::Connected:
		return "connected";
	case WifiState::Failed:
		return "failed";
	}
	return "?";
}

} // namespace

WifiSvc *WifiSvc::inst_ = nullptr;

WifiSvc::WifiSvc(IWifi *wifi) : wifi_(wifi)
{
}

int WifiSvc::init()
{
	inst_ = this;
	return 0;
}

ssize_t WifiSvc::ctrlWrite(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	(void)conn;
	(void)attr;
	(void)flags;
	if (offset != 0 || len == 0 || inst_ == nullptr || inst_->wifi_ == nullptr) {
		return len;
	}
	const uint8_t *p = static_cast<const uint8_t *>(buf);
	IWifi *wifi = inst_->wifi_;
	int rc = -ENOTSUP;

	if (p[0] == 0 && len >= 2) {
		uint8_t sl = p[1];

		if (len >= static_cast<uint16_t>(3 + sl)) {
			uint8_t pl = p[2 + sl];
			if (len >= static_cast<uint16_t>(3 + sl + pl)) {
				char ssid[33] = {};
				char pass[65] = {};

				memcpy(ssid, p + 2, sl);
				memcpy(pass, p + 3 + sl, pl);
				rc = wifi->connect(ssid, pass);
			}
		}
	} else if (p[0] == 1 && len >= 2) {
		char url[160] = {};
		size_t want = static_cast<size_t>(len - 1);
		size_t n = want < sizeof(url) - 1 ? want : sizeof(url) - 1;

		memcpy(url, p + 1, n);
		rc = wifi->fetch(url);
	} else if (p[0] == 2) {
		rc = wifi->disconnect();
	} else if (p[0] == 3) {
		rc = wifi->forget();
	}
	Log::i("ble", "wifi ctrl op=%u rc=%d", p[0], rc);
	return len;
}

ssize_t WifiSvc::statRead(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			  void *buf, uint16_t len, uint16_t offset)
{
	(void)conn;
	(void)attr;
	if (offset > 0) {
		return 0;
	}
	char out[96] = {};
	int n = 0;

	if (inst_ == nullptr || inst_->wifi_ == nullptr) {
		n = snprintf(out, sizeof(out), "wifi disabled");
	} else {
		IWifi *wifi = inst_->wifi_;
		char ipb[16] = {};
		uint16_t rlen = 0;

		wifi->ip(ipb, sizeof(ipb));
		(void)wifi->resp(nullptr, 0, &rlen);
		n = snprintf(out, sizeof(out), "state=%s ip=%s err=%d http=%u len=%u",
			     stateName(wifi->state()), ipb, wifi->lastErr(),
			     wifi->httpCode(), rlen);
	}
	if (n <= 0) {
		return 0;
	}
	uint16_t take = static_cast<uint16_t>(n) < len ? static_cast<uint16_t>(n) : len;

	memcpy(buf, out, take);
	return take;
}

} // namespace zb
