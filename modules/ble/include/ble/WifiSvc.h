// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <cstdint>

#include <zephyr/bluetooth/gatt.h>

#include <interfaces/IWifi.h>

namespace zb {

/** @brief BLE Wi-Fi control service (credentials + HTTP trigger). */
class WifiSvc final {
public:
	/** @brief Control characteristic write. */
	static ssize_t ctrlWrite(struct bt_conn *conn, const struct bt_gatt_attr *attr,
				 const void *buf, uint16_t len, uint16_t offset, uint8_t flags);

	/** @brief Status characteristic read. */
	static ssize_t statRead(struct bt_conn *conn, const struct bt_gatt_attr *attr,
				void *buf, uint16_t len, uint16_t offset);

	/** @brief Bind Wi-Fi link (nullable). */
	explicit WifiSvc(IWifi *wifi);

	/** @brief Register singleton handler context. */
	int init();

private:
	IWifi *wifi_ = nullptr;
	static WifiSvc *inst_;
};

} // namespace zb
