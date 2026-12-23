// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/IStore.h>

namespace zb {

/** @brief NV database stub. */
class NvDb final : public IStore {
public:
	/** @brief Write key. */
	int put(const char *key, const void *data, uint16_t len) override;

	/** @brief Read key. */
	int get(const char *key, void *data, uint16_t *len) override;

	/** @brief Delete key. */
	int del(const char *key) override;
};

} // namespace zb
