// SPDX-License-Identifier: Apache-2.0

#include <wifi/WifiLink.h>

#include <errno.h>

namespace zb {

int WifiLink::init()
{
	return 0;
}

int WifiLink::start()
{
	return -ENOSYS;
}

void WifiLink::stop()
{
}

bool WifiLink::up()
{
	return false;
}

int WifiLink::send(const uint8_t *, uint16_t)
{
	return -ENOSYS;
}

} // namespace zb
