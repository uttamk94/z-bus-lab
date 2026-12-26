// SPDX-License-Identifier: Apache-2.0

#include <storage/Fs.h>

#include <errno.h>
#include <string.h>

#include <zephyr/fs/littlefs.h>
#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>

#include <log/Log.h>

FS_LITTLEFS_DECLARE_DEFAULT_CONFIG(lfsCfg);

namespace zb {

int Fs::init()
{
	mnt_.type = FS_LITTLEFS;
	mnt_.fs_data = &lfsCfg;
	mnt_.storage_dev = reinterpret_cast<void *>(
		static_cast<uintptr_t>(FIXED_PARTITION_ID(littlefs_partition)));
	mnt_.mnt_point = "/lfs";

	int rc = fs_mount(&mnt_);
	if (rc != 0) {
		Log::e("fs", "mount fail %d", rc);
		return rc;
	}
	ok_ = true;
	return 0;
}

bool Fs::ok() const
{
	return ok_;
}

int Fs::read(const char *path, void *buf, uint16_t *len)
{
	if (!ok_ || path == nullptr || buf == nullptr || len == nullptr) {
		return -ENODEV;
	}
	Lock lk(m_);
	struct fs_file_t file {};
	int rc = fs_open(&file, path, FS_O_READ);
	if (rc != 0) {
		return rc;
	}
	ssize_t n = fs_read(&file, buf, *len);
	fs_close(&file);
	if (n < 0) {
		return static_cast<int>(n);
	}
	*len = static_cast<uint16_t>(n);
	return 0;
}

int Fs::write(const char *path, const void *buf, uint16_t len)
{
	if (!ok_ || path == nullptr || buf == nullptr) {
		return -ENODEV;
	}
	Lock lk(m_);
	struct fs_file_t file {};
	int rc = fs_open(&file, path, FS_O_CREATE | FS_O_TRUNC | FS_O_WRITE);
	if (rc != 0) {
		return rc;
	}
	ssize_t n = fs_write(&file, buf, len);
	if (n < 0) {
		fs_close(&file);
		return static_cast<int>(n);
	}
	rc = fs_close(&file);
	if (rc != 0) {
		return rc;
	}
	return n == len ? 0 : -EIO;
}

int Fs::rm(const char *path)
{
	if (!ok_ || path == nullptr) {
		return -ENODEV;
	}
	Lock lk(m_);
	return fs_unlink(path);
}

int Fs::info(uint32_t *total, uint32_t *free)
{
	if (!ok_ || total == nullptr || free == nullptr) {
		return -ENODEV;
	}
	struct fs_statvfs st {};
	Lock lk(m_);
	int rc = fs_statvfs("/lfs", &st);
	if (rc != 0) {
		return rc;
	}
	*total = static_cast<uint32_t>(st.f_blocks * st.f_bsize);
	*free = static_cast<uint32_t>(st.f_bfree * st.f_bsize);
	return 0;
}

} // namespace zb
