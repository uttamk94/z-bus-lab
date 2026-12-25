// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <cstdint>

#include <interfaces/Frame.h>
#include <platform/Mutex.h>

namespace zb {

/** @brief Fixed-block payload pool over caller memory. */
class Pool {
public:
	/** @brief Create empty pool (call init). */
	Pool() = default;

	/** @brief Init slabs over mem. */
	void init(uint8_t *mem, size_t blkSize, size_t cnt);

	/** @brief Alloc frame (1 ref owned by caller). */
	Frame alloc();

	/** @brief Free blocks left. */
	int left() const;

private:
	static void rel(Block *b);

	Mutex m_;
	Block *head_ = nullptr;
	size_t cnt_ = 0;
};

} // namespace zb
