// SPDX-License-Identifier: Apache-2.0

#include <ble/BleConn.h>

#include <errno.h>
#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>

#include <ble/BleAdv.h>
#include <log/Log.h>

namespace zb {

struct bt_conn_cb BleConn::connCb_ = {};
struct bt_conn_auth_cb BleConn::authCb_ = {};
struct bt_gatt_cb BleConn::gattCb_ = {};
struct k_work BleConn::mtuWork_ = {};
struct bt_gatt_exchange_params BleConn::mtuParams_ = {};
struct bt_conn *BleConn::conn_ = nullptr;
bool BleConn::up_ = false;
char BleConn::peer_[32] = {};

void BleConn::init()
{
	connCb_.connected = onConn;
	connCb_.disconnected = onDisc;
	connCb_.security_changed = onSec;
	bt_conn_cb_register(&connCb_);
	gattCb_.att_mtu_updated = onMtu;
	bt_gatt_cb_register(&gattCb_);
	mtuParams_.func = mtuDone;
	k_work_init(&mtuWork_, mtuFn);

	authCb_.pairing_confirm = onPair;
	authCb_.cancel = onCancel;
	bt_conn_auth_cb_register(&authCb_);
}

bool BleConn::up()
{
	return up_;
}

const char *BleConn::peer()
{
	return peer_;
}

struct bt_conn *BleConn::conn()
{
	return conn_;
}

void BleConn::drop()
{
	if (conn_ != nullptr) {
		bt_conn_disconnect(conn_, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
	}
}

void BleConn::onConn(struct bt_conn *conn, uint8_t err)
{
	if (err != 0) {
		Log::w("ble", "connect fail %u", err);
		return;
	}
	struct bt_conn_info info {};
	if (bt_conn_get_info(conn, &info) == 0 && info.le.dst != nullptr) {
		bt_addr_le_to_str(info.le.dst, peer_, sizeof(peer_));
	} else {
		peer_[0] = '\0';
	}
	conn_ = bt_conn_ref(conn);
	up_ = true;
	BleAdv::noteConn();
	Log::i("ble", "connected %s", peer_);
	k_work_submit(&mtuWork_);
}

void BleConn::onMtu(struct bt_conn *conn, uint16_t tx, uint16_t rx)
{
	(void)conn;
	Log::i("ble", "mtu tx=%u rx=%u", tx, rx);
}

void BleConn::mtuFn(struct k_work *w)
{
	(void)w;
	if (conn_ != nullptr) {
		int rc = bt_gatt_exchange_mtu(conn_, &mtuParams_);

		if (rc != 0) {
			Log::w("ble", "mtu exchange fail %d", rc);
		}
	}
}

void BleConn::mtuDone(struct bt_conn *conn, uint8_t err,
		      struct bt_gatt_exchange_params *params)
{
	(void)params;
	Log::i("ble", "mtu done err=%u mtu=%u", err, bt_gatt_get_mtu(conn));
}

void BleConn::onDisc(struct bt_conn *conn, uint8_t reason)
{
	(void)conn;
	Log::i("ble", "disconnected reason=%u", reason);
	if (conn_ != nullptr) {
		bt_conn_unref(conn_);
		conn_ = nullptr;
	}
	up_ = false;
	peer_[0] = '\0';
	BleAdv::restartDeferred();
}

void BleConn::onSec(struct bt_conn *conn, bt_security_t level, enum bt_security_err err)
{
	Log::i("ble", "security lvl=%d err=%d", static_cast<int>(level), static_cast<int>(err));
	if (err == BT_SECURITY_ERR_PIN_OR_KEY_MISSING) {
		struct bt_conn_info info {};
		if (bt_conn_get_info(conn, &info) == 0 && info.le.dst != nullptr) {
			bt_unpair(info.id, info.le.dst);
			Log::i("ble", "stale bond deleted");
		}
	}
}

void BleConn::onPair(struct bt_conn *conn)
{
	(void)conn;
	Log::i("ble", "pairing confirm (just works)");
}

void BleConn::onCancel(struct bt_conn *conn)
{
	(void)conn;
	Log::w("ble", "pairing cancelled");
}

} // namespace zb
