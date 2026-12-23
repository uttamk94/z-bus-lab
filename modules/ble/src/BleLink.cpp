// SPDX-License-Identifier: Apache-2.0

#include <ble/BleLink.h>

#include <errno.h>

namespace zb {

int BleLink::init()
{
	return 0;
}

int BleLink::start()
{
	return -ENOSYS;
}

void BleLink::stop()
{
}

bool BleLink::up()
{
	return false;
}

int BleLink::send(const uint8_t *, uint16_t)
{
	return -ENOSYS;
}

} // namespace zb
