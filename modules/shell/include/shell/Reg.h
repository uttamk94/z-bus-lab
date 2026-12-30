// SPDX-License-Identifier: Apache-2.0

#pragma once

namespace zb {

class ISensor;
class Cfg;
class Nvs;
class LogStore;
class Fs;
class Bus;
class FilterSvc;
class Poll;
class Pool;
class BleLink;
class IWifi;

/** @brief Shell instance registry (debug shell only). */
class Reg {
public:
	static ISensor *s160;
	static ISensor *s280;
	static ISensor *smax;
	static ISensor *s04;
	static Cfg *cfg;
	static LogStore *logStore;
	static Nvs *nvs;
	static Fs *fs;
	static Bus *bus;
	static FilterSvc *filter;
	static Poll *poll;
	static Pool *pool;
	static BleLink *ble;
	static IWifi *wifi;
};

} // namespace zb
