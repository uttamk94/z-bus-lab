// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <zephyr/device.h>

#include <interfaces/ISensor.h>

namespace zb {

/** @brief HC-SR04 distance sensor (Zephyr sensor API). */
class Hc04 final : public ISensor {
public:
	/** @brief Bind sensor device. */
	explicit Hc04(const device *dev);

	/** @brief True if sensor ready. */
	bool ok() const;

	/** @brief Read one sample. */
	int read(Sample &out) override;

	/** @brief Sensor name. */
	const char *name() const override;

private:
	const device *dev_;
};

} // namespace zb
