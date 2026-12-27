// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/IStep.h>

namespace zb {

/** @brief Moving-average step. */
class Avg final : public IStep {
public:
	/** @brief Set window (clamped 1..16). */
	explicit Avg(int win);

	/** @brief Average payload in place. */
	bool run(Frame &f, Pool &pool) override;

	/** @brief Set window (resets state). */
	void setWin(int win);

private:
	int win_;
	int head_ = 0;
	int cnt_ = 0;
	float sum_[8] = {};
	float buf_[8][16] = {};
};

} // namespace zb
