// SPDX-License-Identifier: Apache-2.0

#include "App.h"

#include <errno.h>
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

#ifdef CONFIG_APP_HC04
	hc04_ = std::make_unique<Hc04>(DEVICE_DT_GET(DT_NODELABEL(hc04)));
	bool ok04 = hc04_->ok();
	Log::i("app", "hc04 %s", ok04 ? "ok" : "not ready");
#ifdef CONFIG_APP_SHELL
	Reg::s04 = hc04_.get();
#endif
#endif

#ifdef CONFIG_APP_STORAGE
	nvs_ = std::make_unique<Nvs>();
	int krc = nvs_->init();
	Log::i("app", "kv %s", krc == 0 ? "ok" : "fail");
	cfg_ = std::make_unique<Cfg>();
	int crc = cfg_->init(*nvs_);
	Log::i("app", "cfg %s win=%d", crc == 0 ? "ok" : "fail", cfg_->filterWin());
	Log::set(static_cast<Lv>(cfg_->logLvl()));
	fs_ = std::make_unique<Fs>();
	int frc = fs_->init();
	Log::i("app", "fs %s", frc == 0 ? "ok" : "fail");
#ifdef CONFIG_APP_SHELL
	Reg::cfg = cfg_.get();
	Reg::nvs = nvs_.get();
	Reg::fs = fs_.get();
#endif
#endif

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
#ifdef CONFIG_APP_STORAGE
		filter_ = std::make_unique<FilterSvc>(filtIn_, filtOut_, pool_, cfg_->filterWin());
#else
		filter_ = std::make_unique<FilterSvc>(filtIn_, filtOut_, pool_, CONFIG_APP_FILTER_WIN);
#endif
		filter_->init();
		poll_ = std::make_unique<Poll>(bus_, pool_);
		poll_->init();
#ifdef CONFIG_APP_LOGSTORE
		logStore_ = std::make_unique<LogStore>(pool_);
		int lrc = logStore_->init();
		Log::i("app", "logstore %s", lrc == 0 ? "ok" : "fail");
#endif
#ifdef CONFIG_APP_SHELL
		Reg::bus = &bus_;
		Reg::filter = filter_.get();
		Reg::poll = poll_.get();
		Reg::pool = &pool_;
#ifdef CONFIG_APP_LOGSTORE
		Reg::logStore = logStore_.get();
#endif
#endif
		int left = pool_.left();
		Log::i("app", "pool %s left=%d", mem != nullptr ? "ok" : "fail", left);
	}
#endif

#ifdef CONFIG_APP_WIFI
	{
		Nvs *wnvs = nullptr;
#ifdef CONFIG_APP_STORAGE
		wnvs = nvs_.get();
#endif
		wifi_ = std::make_unique<WifiLink>(wnvs);
		int wrc = wifi_->init();
		Log::i("app", "wifi %s", wrc == 0 ? "ok" : "fail");
#ifdef CONFIG_APP_SHELL
		Reg::wifi = wifi_.get();
#endif
	}
#endif

#ifdef CONFIG_APP_BLE
	Bus *bbus = nullptr;
	Pool *bpool = nullptr;
	LogStore *bstore = nullptr;
	IWifi *bwifi = nullptr;
#ifdef CONFIG_APP_FILTER
	bbus = &bus_;
	bpool = &pool_;
#ifdef CONFIG_APP_LOGSTORE
	bstore = logStore_.get();
#endif
#endif
#ifdef CONFIG_APP_WIFI
	bwifi = wifi_.get();
#endif
	ble_ = std::make_unique<BleLink>(bbus, bpool, bstore, bwifi);
	int brc = ble_->init();
	Log::i("app", "ble %s", brc == 0 ? "ok" : "fail");
#ifdef CONFIG_APP_SHELL
	Reg::ble = ble_.get();
#endif
#endif

#ifdef CONFIG_APP_BMI160
	bus16_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x68, i2cM_);
	bmi160_ = std::make_unique<Bmi160>(DEVICE_DT_GET(DT_NODELABEL(bmi160)), *bus16_);
	bool ok160 = bmi160_->ok();
	Log::i("app", "bmi160 %s", ok160 ? "ok" : "not ready");
#ifdef CONFIG_APP_SHELL
	Reg::s160 = bmi160_.get();
#endif
#endif

#ifdef CONFIG_APP_BMI280
	bus28_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x68, i2cM_);
	bmi280_ = std::make_unique<Bmi280>(*bus28_);
	bool ok280 = bmi280_->ok();
	Log::i("app", "bmi280 %s", ok280 ? "ok" : "not ready");
#ifdef CONFIG_APP_SHELL
	Reg::s280 = bmi280_.get();
#endif
#endif

#ifdef CONFIG_APP_MAX30105
	bus01_ = std::make_unique<I2c>(DEVICE_DT_GET(DT_NODELABEL(i2c0)), 0x57, i2cM_);
	max30105_ = std::make_unique<Max30105>(*bus01_);
	bool okMax = max30105_->ok();
	Log::i("app", "max30105 %s", okMax ? "ok" : "not ready");
#ifdef CONFIG_APP_SHELL
	Reg::smax = max30105_.get();
#endif
#endif

	return 0;
}

int App::start()
{
#ifdef CONFIG_APP_WIFI
	if (wifi_->start() != 0) {
		Log::w("app", "wifi start fail");
	}
#endif
#ifdef CONFIG_APP_BLE
	if (ble_->start() != 0) {
		Log::w("app", "ble adv start fail");
	}
#endif
#ifdef CONFIG_APP_FILTER
#ifdef CONFIG_APP_LOGSTORE
	if (logStore_->start() != 0) {
		Log::e("app", "logstore start fail");
		return -EIO;
	}
#endif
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
	Log::i("app", "Hello, C++ world!");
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
	Log::i("app", "Hello, C++ world!");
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
			float v0 = f.f32()[0];
			float v2 = f.f32()[2];
			Log::i("cons", "raw id=%d seq=%u v0=%.1f v2=%.2f", f.id, f.seq,
			       static_cast<double>(v0), static_cast<double>(v2));
			f.dec();
			continue;
		}
		if (self->filtOut_.get(f, 0)) {
			float v0 = f.f32()[0];
			float v6 = f.f32()[6];
			Log::i("cons", "filt id=%d seq=%u v0=%.1f v6=%.1f", f.id, f.seq,
			       static_cast<double>(v0), static_cast<double>(v6));
			f.dec();
		}
	}
}
#endif

} // namespace zb
