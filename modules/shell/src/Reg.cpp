// SPDX-License-Identifier: Apache-2.0

#include <shell/Reg.h>

namespace zb {

ISensor *Reg::s160 = nullptr;
ISensor *Reg::s280 = nullptr;
ISensor *Reg::smax = nullptr;
ISensor *Reg::s04 = nullptr;
Cfg *Reg::cfg = nullptr;
LogStore *Reg::logStore = nullptr;
Nvs *Reg::nvs = nullptr;
Fs *Reg::fs = nullptr;
Bus *Reg::bus = nullptr;
FilterSvc *Reg::filter = nullptr;
Poll *Reg::poll = nullptr;
Pool *Reg::pool = nullptr;
BleLink *Reg::ble = nullptr;
IWifi *Reg::wifi = nullptr;

} // namespace zb
