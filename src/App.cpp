// SPDX-License-Identifier: Apache-2.0

#include "App.h"

#include <errno.h>
#include <iostream>
#include <new>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>

#ifdef CONFIG_ESP_SPIRAM
#include <zephyr/multi_heap/shared_multi_heap.h>
#endif

#include <interfaces/Sample.h>
#include <log/Log.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Thread.h>

#ifdef CONFIG_APP_SHELL
#include <shell/Reg.h>
#endif

namespace zb {
namespace {

#ifndef CONFIG_APP_FILTER
struct Ctx {
	MsgQ<Sample> *q;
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
#endif

} // namespace

int App::init()
{
	Log::i("app", "init");

#ifdef CONFIG_APP_FILTER
	{
		const size_t blk = 4096;
		const size_t stride = (sizeof(Block) + blk + 15) & ~static_cast<size_t>(15);
		const size_t bytes = stride * 64;
		void *mem = nullptr;
#ifdef CONFIG_ESP_SPIRAM
		mem = shared_multi_heap_alloc(SMH_REG_ATTR_EXTERNAL, bytes);
#endif
		if (mem == nullptr) {
			mem = new (std::nothrow) uint8_t[bytes];
		}
		poolMem_ = mem;
		pool_.init(static_cast<uint8_t *>(mem), blk, 64);
		bus_.init();
		bus_.sub(rawQ_);
		bus_.sub(filtIn_);
		filter_ = std::make_unique<FilterSvc>(filtIn_, filtOut_, pool_);
		filter_->init();
		poll_ = std::make_unique<Poll>(bus_, pool_);
		poll_->init();
#ifdef CONFIG_APP_SHELL
		Reg::bus = &bus_;
		Reg::filter = filter_.get();
		Reg::poll = poll_.get();
		Reg::pool = &pool_;
#endif
		Log::i("app", "pool %s left=%d", mem != nullptr ? "ok" : "fail", pool_.left());
	}
#endif

#ifdef CONFIG_APP_BMI160
	bus16_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x68, i2cM_);
	bmi160_ = std::make_unique<Bmi160>(DEVICE_DT_GET(DT_NODELABEL(bmi160)), *bus16_);
	Log::i("app", "bmi160 %s", bmi160_->ok() ? "ok" : "not ready");
#ifdef CONFIG_APP_SHELL
	Reg::s160 = bmi160_.get();
#endif
#endif

#ifdef CONFIG_APP_BMI280
	bus28_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x68, i2cM_);
	bmi280_ = std::make_unique<Bmi280>(*bus28_);
	Log::i("app", "bmi280 %s", bmi280_->ok() ? "ok" : "not ready");
#ifdef CONFIG_APP_SHELL
	Reg::s280 = bmi280_.get();
#endif
#endif

#ifdef CONFIG_APP_MAX30105
	bus01_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x57, i2cM_);
	max30105_ = std::make_unique<Max30105>(*bus01_);
	Log::i("app", "max30105 %s", max30105_->ok() ? "ok" : "not ready");
#ifdef CONFIG_APP_SHELL
	Reg::smax = max30105_.get();
#endif
#endif

#ifdef CONFIG_APP_STORAGE
	nvs_ = std::make_unique<Nvs>();
	Log::i("app", "nvs %s", nvs_->init() == 0 ? "ok" : "fail");
	fs_ = std::make_unique<Fs>();
	Log::i("app", "fs %s", fs_->init() == 0 ? "ok" : "fail");
#ifdef CONFIG_APP_SHELL
	Reg::nvs = nvs_.get();
	Reg::fs = fs_.get();
#endif
#endif

	return 0;
}

int App::start()
{
#ifdef CONFIG_APP_FILTER
	if (bus_.start() != 0 || filter_->start() != 0 || poll_->start() != 0) {
		Log::e("app", "pipeline start fail");
		return -EIO;
	}
	runCons_.store(true);
	if (cons_.start(consLoop, this, 2048, 6, "cons") != 0) {
		Log::e("app", "cons start fail");
		return -EIO;
	}
	Log::i("app", "pipeline ok");
	std::cout << "Hello, C++ world!" << std::endl;
	return 0;
#else
	Mutex m;
	MsgQ<Sample> q{4};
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
#endif
}

#ifdef CONFIG_APP_FILTER
void App::consLoop(void *arg)
{
	auto *self = static_cast<App *>(arg);

	while (self->runCons_.load()) {
		Frame f;

		if (self->rawQ_.get(f, 100)) {
			Log::i("cons", "raw id=%d seq=%u v0=%.1f v2=%.2f", f.id,
			       f.seq, static_cast<double>(f.f32()[0]),
			       static_cast<double>(f.f32()[2]));
			f.dec();
			continue;
		}
		if (self->filtOut_.get(f, 0)) {
			Log::i("cons", "filt id=%d seq=%u v0=%.1f v6=%.1f", f.id,
			       f.seq, static_cast<double>(f.f32()[0]),
			       static_cast<double>(f.f32()[6]));
			f.dec();
		}
	}
}
#endif

} // namespace zb
