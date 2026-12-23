// SPDX-License-Identifier: Apache-2.0

#include <services/FilterSvc.h>

#include <errno.h>

namespace zb {

int FilterSvc::init()
{
	return 0;
}

int FilterSvc::start()
{
	return -ENOSYS;
}

void FilterSvc::stop()
{
}

} // namespace zb
