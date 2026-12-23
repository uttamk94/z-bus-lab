// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief File access interface. */
class IFs {
public:
	virtual ~IFs() = default;

	/** @brief Read file. */
	virtual int read(const char *path, void *buf, uint16_t *len) = 0;

	/** @brief Write file. */
	virtual int write(const char *path, const void *buf, uint16_t len) = 0;
};

} // namespace zb
