// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>

namespace zb {

/** @brief BLE connection and pairing state. */
class BleConn final {
public:
	/** @brief Register connection and auth callbacks. */
	static void init();

	/** @brief True if a peer is connected. */
	static bool up();

	/** @brief Peer address string. */
	static const char *peer();

	/** @brief Current connection (borrowed). */
	static struct bt_conn *conn();

	/** @brief Disconnect current peer. */
	static void drop();

private:
	/** @brief Connection established callback. */
	static void onConn(struct bt_conn *conn, uint8_t err);

	/** @brief Connection lost callback. */
	static void onDisc(struct bt_conn *conn, uint8_t reason);

	/** @brief Security level changed callback. */
	static void onSec(struct bt_conn *conn, bt_security_t level, enum bt_security_err err);

	/** @brief Accept Just Works pairing. */
	static void onPair(struct bt_conn *conn);

	/** @brief Pairing cancelled callback. */
	static void onCancel(struct bt_conn *conn);

	/** @brief ATT MTU updated callback. */
	static void onMtu(struct bt_conn *conn, uint16_t tx, uint16_t rx);

	/** @brief MTU exchange work handler. */
	static void mtuFn(struct k_work *w);

	/** @brief MTU exchange completion callback. */
	static void mtuDone(struct bt_conn *conn, uint8_t err,
			    struct bt_gatt_exchange_params *params);

	static struct bt_conn_cb connCb_;
	static struct bt_conn_auth_cb authCb_;
	static struct bt_gatt_cb gattCb_;
	static struct k_work mtuWork_;
	static struct bt_gatt_exchange_params mtuParams_;
	static struct bt_conn *conn_;
	static bool up_;
	static char peer_[32];
};

} // namespace zb
