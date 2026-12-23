// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/IFs.h>

namespace zb {

/** @brief littlefs file access stub. */
class Fs final : public IFs {
public:
	/** @brief Read file. */
	int read(const char *path, void *buf, uint16_t *len) override;

	/** @brief Write file. */
	int write(const char *path, const void *buf, uint16_t len) override;
};

} // namespace zb
