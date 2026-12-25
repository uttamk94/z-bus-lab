// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <cstdint>
#include <new>

#include <zephyr/kernel.h>

namespace zb {

/** @brief Typed Zephyr message queue. */
template <typename T> class MsgQ {
public:
	/** @brief Create queue with depth. */
	explicit MsgQ(uint32_t depth)
	{
		buf_ = new (std::nothrow) char[depth * sizeof(T)];
		k_msgq_init(&q_, buf_, sizeof(T), depth);
	}

	/** @brief Free queue buffer. */
	~MsgQ()
	{
		delete[] buf_;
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

	/** @brief Get item, wait ms. */
	bool get(T &item, uint32_t ms)
	{
		return k_msgq_get(&q_, &item, K_MSEC(ms)) == 0;
	}

private:
	k_msgq q_{};
	alignas(8) char *buf_ = nullptr;
};

} // namespace zb
