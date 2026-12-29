// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <zephyr/kernel.h>

namespace zb {

/** @brief BLE advertising control. */
class BleAdv final {
public:
	/** @brief Start advertising. */
	static int start();

	/** @brief Stop advertising. */
	static void stop();

	/** @brief True if advertising. */
	static bool on();

	/** @brief Note advertising stopped by connection. */
	static void noteConn();

	/** @brief Restart advertising after a delay. */
	static void restartDeferred();

private:
	/** @brief Deferred advertising restart handler. */
	static void retry(struct k_work *w);

	static bool on_;
	static bool workInit_;
	static struct k_work_delayable work_;
};

} // namespace zb
