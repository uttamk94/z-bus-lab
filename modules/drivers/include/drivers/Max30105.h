// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/ISensor.h>
#include <platform/I2c.h>

namespace zb {

/** @brief MAX30105 pulse sensor (raw I2C). */
class Max30105 final : public ISensor {
public:
	/** @brief Bind bus and probe/config chip. */
	explicit Max30105(I2c &bus);

	/** @brief True if chip ok. */
	bool ok() const;

	/** @brief Read one sample. */
	int read(Sample &out) override;

	/** @brief Sensor name. */
	const char *name() const override;

private:
	I2c &bus_;
	bool ok_ = false;
};

} // namespace zb
