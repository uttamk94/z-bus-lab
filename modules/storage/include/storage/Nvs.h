// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

#include <zephyr/kvss/nvs.h>

#include <platform/Mutex.h>

namespace zb {

/** @brief Raw kvss NVS on the dedicated nvs partition. */
class Nvs {
public:
	/** @brief Mount NVS instance. */
	int init();

	/** @brief True if mounted. */
	bool ok() const;

	/** @brief Write id. */
	int put(uint16_t id, const void *data, uint16_t len);

	/** @brief Read id. */
	int get(uint16_t id, void *data, uint16_t *len);

	/** @brief Delete id. */
	int del(uint16_t id);

	/** @brief Free bytes. */
	int stats();

private:
	struct nvs_fs fs_{};
	Mutex m_;
	uint8_t *bounce_ = nullptr;
	bool ok_ = false;
};

} // namespace zb
