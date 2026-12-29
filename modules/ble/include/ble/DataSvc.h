// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>

#include <zephyr/bluetooth/gatt.h>

#include <interfaces/Frame.h>
#include <interfaces/ISvc.h>
#include <platform/MsgQ.h>
#include <platform/Thread.h>

namespace zb {

class Bus;

/** @brief BLE data service (derived frame notify). */
class DataSvc final : public ISvc {
public:
	/** @brief CCCD change callback. */
	static void cfgChanged(const struct bt_gatt_attr *attr, uint16_t value);

	/** @brief Bind bus (nullable). */
	explicit DataSvc(Bus *bus);

	/** @brief Subscribe to bus. */
	int init() override;

	/** @brief Start notify thread. */
	int start() override;

	/** @brief Stop notify thread. */
	void stop() override;

	/** @brief Sent notification count. */
	uint32_t sent() const;

	/** @brief Dropped frame count. */
	uint32_t dropped() const;

private:
	/** @brief Notify thread body. */
	static void loop(void *arg);

	Bus *bus_ = nullptr;
	MsgQ<Frame> q_{16};
	Thread thr_;
	std::atomic<bool> run_{false};
	std::atomic<uint32_t> sent_{0};
	std::atomic<uint32_t> drop_{0};
	bool started_ = false;
	static bool sub_;
};

} // namespace zb
