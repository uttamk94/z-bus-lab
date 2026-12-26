// SPDX-License-Identifier: Apache-2.0

#include <storage/Nvs.h>

#include <errno.h>
#include <new>
#include <string.h>

#include <zephyr/drivers/flash.h>
#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>

#include <log/Log.h>

namespace zb {
namespace {

constexpr size_t kBounce = 4096;

} // namespace

int Nvs::init()
{
	fs_.flash_device = FIXED_PARTITION_DEVICE(storage_partition);
	if (!device_is_ready(fs_.flash_device)) {
		Log::w("nvs", "flash not ready");
		return -ENODEV;
	}
	fs_.offset = FIXED_PARTITION_OFFSET(storage_partition);
	struct flash_pages_info info {};

	int rc = flash_get_page_info_by_offs(fs_.flash_device, fs_.offset, &info);
	if (rc != 0) {
		Log::e("nvs", "page info fail %d", rc);
		return rc;
	}
	fs_.sector_size = info.size;
	fs_.sector_count = static_cast<uint16_t>(FIXED_PARTITION_SIZE(storage_partition) / info.size);
	rc = nvs_mount(&fs_);
	if (rc != 0) {
		Log::e("nvs", "mount fail %d", rc);
		return rc;
	}
	bounce_ = new (std::nothrow) uint8_t[kBounce];
	if (bounce_ == nullptr) {
		return -ENOMEM;
	}
	ok_ = true;
	return 0;
}

bool Nvs::ok() const
{
	return ok_;
}

int Nvs::put(uint16_t id, const void *data, uint16_t len)
{
	if (!ok_) {
		return -ENODEV;
	}
	if (data == nullptr && len > 0) {
		return -EINVAL;
	}
	const void *src = data;

	Lock lk(m_);
	// Stage unaligned sources: some flash paths (MCUboot) reject them.
	if (len > 0 && (reinterpret_cast<uintptr_t>(data) & 3U) != 0U) {
		if (len > kBounce) {
			return -EMSGSIZE;
		}
		memcpy(bounce_, data, len);
		src = bounce_;
	}
	ssize_t rc = nvs_write(&fs_, id, src, len);

	return rc < 0 ? static_cast<int>(rc) : 0;
}

int Nvs::get(uint16_t id, void *data, uint16_t *len)
{
	if (!ok_ || data == nullptr || len == nullptr) {
		return -ENODEV;
	}
	Lock lk(m_);
	ssize_t rc = nvs_read(&fs_, id, data, *len);
	if (rc < 0) {
		return static_cast<int>(rc);
	}
	if (static_cast<size_t>(rc) > *len) {
		*len = static_cast<uint16_t>(rc);
		return -EMSGSIZE;
	}
	*len = static_cast<uint16_t>(rc);
	return 0;
}

int Nvs::del(uint16_t id)
{
	if (!ok_) {
		return -ENODEV;
	}
	Lock lk(m_);
	return nvs_delete(&fs_, id);
}

int Nvs::stats()
{
	if (!ok_) {
		return -ENODEV;
	}
	Lock lk(m_);
	ssize_t freeBytes = nvs_calc_free_space(&fs_);

	return static_cast<int>(freeBytes);
}

} // namespace zb
