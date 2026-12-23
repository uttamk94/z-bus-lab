// SPDX-License-Identifier: Apache-2.0

#include <storage/Fs.h>

#include <errno.h>

namespace zb {

int Fs::read(const char *, void *, uint16_t *)
{
	return -ENOSYS;
}

int Fs::write(const char *, const void *, uint16_t)
{
	return -ENOSYS;
}

} // namespace zb
