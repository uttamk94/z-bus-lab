// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <memory>

#include <platform/Mutex.h>

#ifdef CONFIG_APP_BMI160
#include <drivers/Bmi160.h>
#endif

#ifdef CONFIG_APP_BMI280
#include <drivers/Bmi280.h>
#endif

#ifdef CONFIG_APP_MAX30105
#include <drivers/Max30105.h>
#endif

#ifdef CONFIG_APP_HC04
#include <drivers/Hc04.h>
#endif

#ifdef CONFIG_APP_BLE
#include <ble/BleLink.h>
#endif

#ifdef CONFIG_APP_WIFI
#include <wifi/WifiLink.h>
#endif

#ifdef CONFIG_APP_STORAGE
#include <storage/Cfg.h>
#include <storage/Fs.h>
#include <storage/Nvs.h>
#endif

#ifdef CONFIG_APP_FILTER
#include <platform/Pool.h>
#include <platform/Thread.h>
#include <services/Bus.h>
#include <services/FilterSvc.h>
#include <services/Poll.h>
#endif

#ifdef CONFIG_APP_LOGSTORE
#include <log/LogStore.h>
#endif

namespace zb {

/** @brief App orchestrator and composition root. */
class App {
public:
	/** @brief Init modules in dependency order. */
	int init();

	/** @brief Start modules and run platform self-test. */
	int start();

private:
#ifdef CONFIG_APP_FILTER
	static void consLoop(void *arg);
#endif

	Mutex i2cM_;

#ifdef CONFIG_APP_FILTER
	Pool pool_;
	Bus bus_;
	MsgQ<Frame> rawQ_{16};
	MsgQ<Frame> filtIn_{16};
	MsgQ<Frame> filtOut_{16};
	std::unique_ptr<FilterSvc> filter_;
	std::unique_ptr<Poll> poll_;
#ifdef CONFIG_APP_LOGSTORE
	std::unique_ptr<LogStore> logStore_;
#endif
	Thread cons_;
	std::atomic<bool> runCons_{false};
	void *poolMem_ = nullptr;
#endif

#ifdef CONFIG_APP_BMI160
	std::unique_ptr<I2c> bus16_;
	std::unique_ptr<Bmi160> bmi160_;
#endif

#ifdef CONFIG_APP_BMI280
	std::unique_ptr<I2c> bus28_;
	std::unique_ptr<Bmi280> bmi280_;
#endif

#ifdef CONFIG_APP_MAX30105
	std::unique_ptr<I2c> bus01_;
	std::unique_ptr<Max30105> max30105_;
#endif

#ifdef CONFIG_APP_HC04
	std::unique_ptr<Hc04> hc04_;
#endif

#ifdef CONFIG_APP_STORAGE
	std::unique_ptr<Cfg> cfg_;
	std::unique_ptr<Nvs> nvs_;
	std::unique_ptr<Fs> fs_;
#endif

#ifdef CONFIG_APP_BLE
	std::unique_ptr<BleLink> ble_;
#endif

#ifdef CONFIG_APP_WIFI
	std::unique_ptr<WifiLink> wifi_;
#endif
};

} // namespace zb
