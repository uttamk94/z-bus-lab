// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief Transport link interface. */
class ILink {
public:
	virtual ~ILink() = default;

	/** @brief True if link is up. */
	virtual bool up() = 0;

	/** @brief Send bytes. */
	virtual int send(const uint8_t *data, uint16_t len) = 0;
};

} // namespace zb
