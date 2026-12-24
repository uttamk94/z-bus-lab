// SPDX-License-Identifier: Apache-2.0

#pragma once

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

namespace zb {

/** @brief App orchestrator and composition root. */
class App {
public:
	/** @brief Init modules in dependency order. */
	int init();

	/** @brief Start modules and run platform self-test. */
	int start();

private:
	Mutex i2cM_;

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
};

} // namespace zb
