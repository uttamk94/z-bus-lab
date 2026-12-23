// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief One sensor sample (POD). */
struct Sample {
	uint8_t id = 0;
	uint8_t n = 0;
	int64_t ts = 0;
	float v[4] = {};
};

} // namespace zb
