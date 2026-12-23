// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/ISensor.h>

namespace zb {

/** @brief Temperature sensor stub. */
class Temp final : public ISensor {
public:
	/** @brief Read one sample. */
	int read(Sample &out) override;

	/** @brief Sensor name. */
	const char *name() const override;
};

} // namespace zb
