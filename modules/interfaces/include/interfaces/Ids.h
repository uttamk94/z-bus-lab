// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief Raw NVS ID registry: add new keys here only. */
enum class Id : uint16_t {
	FilterWin = 1,
	LogLvl = 2,
	WifiSsid = 3,
	WifiPass = 4,
};

} // namespace zb
