// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief Sample: v[0..2]=acc xyz, v[3..5]=gyro xyz, v[6]=temp (MAX30105: v[0..2]=IR/red/green raw). */
struct Sample {
	uint8_t id = 0;
	uint8_t n = 0;
	int64_t ts = 0;
	float v[8] = {};
};

} // namespace zb
