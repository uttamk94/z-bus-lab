// SPDX-License-Identifier: Apache-2.0

#include <storage/NvDb.h>

#include <errno.h>

namespace zb {

int NvDb::put(const char *, const void *, uint16_t)
{
	return -ENOSYS;
}

int NvDb::get(const char *, void *, uint16_t *)
{
	return -ENOSYS;
}

int NvDb::del(const char *)
{
	return -ENOSYS;
}

} // namespace zb
