// SPDX-License-Identifier: Apache-2.0

#include <services/Poll.h>

#include <errno.h>

#include <zephyr/kernel.h>

namespace zb {

Poll::Poll(Bus &bus, Pool &pool) : bus_(bus), pool_(pool)
{
}

int Poll::init()
{
	return 0;
}

int Poll::start()
{
	run_.store(true);
	return thr_.start(loop, this, 2048, 6, "poll");
}

void Poll::stop()
{
	run_.store(false);
	thr_.join();
}

void Poll::loop(void *arg)
{
	auto *self = static_cast<Poll *>(arg);

	while (self->run_.load()) {
		k_msleep(100);
	}
}

} // namespace zb
