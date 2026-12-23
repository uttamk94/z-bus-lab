// SPDX-License-Identifier: Apache-2.0

#include <drivers/Temp.h>

#include <errno.h>

namespace zb {

int Temp::read(Sample &)
{
	return -ENOSYS;
}

const char *Temp::name() const
{
	return "temp";
}

} // namespace zb
