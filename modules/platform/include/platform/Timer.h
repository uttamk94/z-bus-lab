// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

#include <zephyr/kernel.h>

namespace zb {

/** @brief Zephyr timer wrapper. */
class Timer {
public:
	using Fn = void (*)(void *);

	/** @brief Create timer. */
	Timer();

	Timer(const Timer &) = delete;
	Timer &operator=(const Timer &) = delete;

	/** @brief Start periodic timer. */
	void start(Fn fn, void *arg, uint32_t periodMs);

	/** @brief Stop timer. */
	void stop();

private:
	static void expiry(k_timer *t);

	k_timer t_{};
	Fn fn_ = nullptr;
	void *arg_ = nullptr;
};

} // namespace zb
