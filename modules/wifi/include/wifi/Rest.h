// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief Minimal HTTP/HTTPS GET client (HTTP/1.0 wire). */
class Rest {
public:
	/** @brief GET url (http://host[:port]/path) into buffer. */
	int fetch(const char *url, char *buf, uint16_t *len, uint16_t *code);
};

} // namespace zb
