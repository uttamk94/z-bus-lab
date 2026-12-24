// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <zephyr/device.h>

#include <interfaces/ISensor.h>
#include <platform/I2c.h>

namespace zb {

/** @brief BMI160 IMU (Zephyr sensor API). */
class Bmi160 final : public ISensor {
public:
	/** @brief Bind sensor device and bus. */
	Bmi160(const device *dev, I2c &bus);

	/** @brief True if sensor ready. */
	bool ok() const;

	/** @brief Read one sample. */
	int read(Sample &out) override;

	/** @brief Sensor name. */
	const char *name() const override;

private:
	const device *dev_;
	I2c &bus_;
};

} // namespace zb
