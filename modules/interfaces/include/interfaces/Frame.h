// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>

namespace zb {

/** @brief Pooled payload block (refcount in refs). */
struct Block {
	std::atomic<int> refs{0};
	uint16_t pad = 0;
	void *owner = nullptr;
	void (*rel)(Block *) = nullptr;
	Block *next = nullptr;
	uint8_t data[0];
};

/** @brief Frame handle: caller owns one ref, inc/dec at queue boundaries. */
struct Frame {
	uint8_t id = 0;
	uint32_t seq = 0;
	int64_t ts = 0;
	uint16_t len = 0;
	Block *blk = nullptr;

	/** @brief True if payload present. */
	bool ok() const
	{
		return blk != nullptr;
	}

	/** @brief Add one ref. */
	void inc() const
	{
		if (blk != nullptr) {
			blk->refs.fetch_add(1);
		}
	}

	/** @brief Drop one ref, release at zero. */
	void dec() const
	{
		if (blk != nullptr && blk->refs.fetch_sub(1) == 1 && blk->rel != nullptr) {
			blk->rel(blk);
		}
	}

	/** @brief Payload bytes. */
	uint8_t *u8() const
	{
		return blk->data;
	}

	/** @brief Payload as floats. */
	float *f32() const
	{
		return reinterpret_cast<float *>(blk->data);
	}
};

} // namespace zb
