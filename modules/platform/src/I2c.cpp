// SPDX-FileCopyrightText: 2026 MIT
// SPDX-License-Identifier: Apache-2.0

#include <platform/I2c.h>

#include <errno.h>

#include <zephyr/drivers/i2c.h>

namespace zb {

I2c::I2c(const device *dev, uint16_t addr, Mutex &m) : dev_(dev), addr_(addr), m_(m)
{
}

bool I2c::ok() const
{
	return dev_ != nullptr && device_is_ready(dev_);
}

Lock I2c::lock()
{
	return Lock(m_);
}

int I2c::rd(uint8_t reg, uint8_t *buf, uint32_t len)
{
	if (!ok()) {
		return -ENODEV;
	}
	Lock lk(m_);
	return i2c_burst_read(dev_, addr_, reg, buf, len);
}

int I2c::wr(uint8_t reg, const uint8_t *buf, uint32_t len)
{
	if (!ok()) {
		return -ENODEV;
	}
	Lock lk(m_);
	return i2c_burst_write(dev_, addr_, reg, buf, len);
}

} // namespace zb
