// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <cstdint>

#include <zephyr/kernel.h>

namespace zb {

/** @brief Typed Zephyr message queue. */
template <typename T, size_t N> class MsgQ {
public:
	/** @brief Create queue. */
	MsgQ()
	{
		k_msgq_init(&q_, buf_, sizeof(T), N);
	}

	MsgQ(const MsgQ &) = delete;
	MsgQ &operator=(const MsgQ &) = delete;

	/** @brief Put item, no wait. */
	bool put(const T &item)
	{
		return k_msgq_put(&q_, &item, K_NO_WAIT) == 0;
	}

	/** @brief Get item, no wait. */
	bool get(T &item)
	{
		return k_msgq_get(&q_, &item, K_NO_WAIT) == 0;
	}

private:
	k_msgq q_{};
	alignas(8) char buf_[N * sizeof(T)];
};

} // namespace zb
