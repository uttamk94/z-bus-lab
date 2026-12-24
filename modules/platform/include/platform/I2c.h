// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

#include <zephyr/device.h>

#include <platform/Mutex.h>

namespace zb {

/** @brief I2C address on a shared, locked bus. */
class I2c {
public:
	/** @brief Bind bus device, address, shared mutex. */
	I2c(const device *dev, uint16_t addr, Mutex &m);

	/** @brief True if bus device ready. */
	bool ok() const;

	/** @brief Lock bus. */
	Lock lock();

	/** @brief Burst-read register. */
	int rd(uint8_t reg, uint8_t *buf, uint32_t len);

	/** @brief Write register. */
	int wr(uint8_t reg, const uint8_t *buf, uint32_t len);

private:
	const device *dev_;
	uint16_t addr_;
	Mutex &m_;
};

} // namespace zb
