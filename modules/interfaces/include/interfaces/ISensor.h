// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/Sample.h>

namespace zb {

/** @brief Sensor interface. */
class ISensor {
public:
	virtual ~ISensor() = default;

	/** @brief Read one sample. */
	virtual int read(Sample &out) = 0;

	/** @brief Sensor name. */
	virtual const char *name() const = 0;
};

} // namespace zb
