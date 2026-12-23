// SPDX-License-Identifier: Apache-2.0

#include <wifi/Rest.h>

#include <errno.h>

namespace zb {

int Rest::fetch(const char *, void *, uint16_t *)
{
	return -ENOSYS;
}

} // namespace zb
