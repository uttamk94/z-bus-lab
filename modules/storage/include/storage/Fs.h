// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

#include <zephyr/fs/fs.h>

#include <interfaces/IFs.h>
#include <platform/Mutex.h>

namespace zb {

/** @brief littlefs file store (littlefs partition). */
class Fs final : public IFs {
public:
	/** @brief Mount littlefs (formats if blank). */
	int init();

	/** @brief True if mounted. */
	bool ok() const;

	/** @brief Read file. */
	int read(const char *path, void *buf, uint16_t *len) override;

	/** @brief Write file. */
	int write(const char *path, const void *buf, uint16_t len) override;

	/** @brief Delete file. */
	int rm(const char *path);

	/** @brief Total/free bytes. */
	int info(uint32_t *total, uint32_t *free);

private:
	struct fs_mount_t mnt_{};
	Mutex m_;
	bool ok_ = false;
};

} // namespace zb
