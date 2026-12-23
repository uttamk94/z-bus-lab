// SPDX-License-Identifier: Apache-2.0

#include <platform/Timer.h>

#include <zephyr/sys/util.h>

namespace zb {

Timer::Timer()
{
	k_timer_init(&t_, expiry, nullptr);
}

void Timer::expiry(k_timer *t)
{
	auto *self = CONTAINER_OF(t, Timer, t_);
	if (self->fn_ != nullptr) {
		self->fn_(self->arg_);
	}
}

void Timer::start(Fn fn, void *arg, uint32_t periodMs)
{
	fn_ = fn;
	arg_ = arg;
	k_timer_start(&t_, K_MSEC(periodMs), K_MSEC(periodMs));
}

void Timer::stop()
{
	k_timer_stop(&t_);
}

} // namespace zb
