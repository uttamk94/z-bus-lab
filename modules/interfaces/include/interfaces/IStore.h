// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief Key-value storage interface. */
class IStore {
public:
	virtual ~IStore() = default;

	/** @brief Write key. */
	virtual int put(const char *key, const void *data, uint16_t len) = 0;

	/** @brief Read key. */
	virtual int get(const char *key, void *data, uint16_t *len) = 0;

	/** @brief Delete key. */
	virtual int del(const char *key) = 0;
};

} // namespace zb
