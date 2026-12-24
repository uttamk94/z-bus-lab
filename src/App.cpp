// SPDX-License-Identifier: Apache-2.0

#include "App.h"

#include <errno.h>
#include <iostream>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>

#include <interfaces/Sample.h>
#include <log/Log.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Thread.h>

namespace zb {
namespace {

struct Ctx {
	MsgQ<Sample, 4> *q;
	Mutex *m;
	int *count;
};

void work(void *arg)
{
	auto *c = static_cast<Ctx *>(arg);
	Sample s{};

	if (c->q->get(s)) {
		Log::i("app", "worker run");
		Lock lk(*c->m);
		*c->count += static_cast<int>(s.v[0]);
	}
}

} // namespace

int App::init()
{
	Log::i("app", "init");

#ifdef CONFIG_APP_BMI160
	bus16_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x68, i2cM_);
	bmi160_ = std::make_unique<Bmi160>(DEVICE_DT_GET(DT_NODELABEL(bmi160)), *bus16_);
	Log::i("app", "bmi160 %s", bmi160_->ok() ? "ok" : "not ready");
#endif

#ifdef CONFIG_APP_BMI280
	bus28_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x68, i2cM_);
	bmi280_ = std::make_unique<Bmi280>(*bus28_);
	Log::i("app", "bmi280 %s", bmi280_->ok() ? "ok" : "not ready");
#endif

#ifdef CONFIG_APP_MAX30105
	bus01_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x57, i2cM_);
	max30105_ = std::make_unique<Max30105>(*bus01_);
	Log::i("app", "max30105 %s", max30105_->ok() ? "ok" : "not ready");
#endif

	return 0;
}

int App::start()
{
	Mutex m;
	MsgQ<Sample, 4> q;
	int count = 0;
	Ctx ctx{&q, &m, &count};
	Thread t;

	if (t.start(work, &ctx, 2048, 5, "test") != 0) {
		Log::e("app", "thread start fail");
		return -EIO;
	}

	Sample s{};
	s.v[0] = 1.f;
	if (!q.put(s)) {
		Log::e("app", "msgq put fail");
		return -EIO;
	}

	t.join();
	Log::d("app", "dbg test");
	Log::i("app", "platform ok count=%d", count);
	std::cout << "Hello, C++ world!" << std::endl;
	return count == 1 ? 0 : -EIO;
}

} // namespace zb
