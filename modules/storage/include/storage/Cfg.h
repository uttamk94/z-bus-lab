// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <zephyr/autoconf.h>

#ifndef CONFIG_APP_FILTER_WIN
#define CONFIG_APP_FILTER_WIN 4
#endif

namespace zb {

class Nvs;

/** @brief App settings model bound to NVS ids. */
class Cfg {
public:
	/** @brief Load values from NVS (defaults if absent). */
	int init(Nvs &store);

	/** @brief Save values to NVS. */
	int save(Nvs &store);

	/** @brief Filter window. */
	int filterWin() const;

	/** @brief Log level (Lv int). */
	int logLvl() const;

	/** @brief Set filter window. */
	void setFilterWin(int v);

	/** @brief Set log level. */
	void setLogLvl(int v);

private:
	int win_ = CONFIG_APP_FILTER_WIN;
	int lvl_ = 2;
};

} // namespace zb
