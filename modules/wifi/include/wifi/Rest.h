// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief REST client stub. */
class Rest {
public:
	/** @brief Fetch URL into buffer. */
	int fetch(const char *url, void *buf, uint16_t *len);
};

} // namespace zb
