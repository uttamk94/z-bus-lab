// SPDX-License-Identifier: Apache-2.0

#include <dsp/Avg.h>

#include <algorithm>
#include <string.h>

namespace zb {

Avg::Avg(int win) : win_(std::clamp(win, 1, 16))
{
}

void Avg::setWin(int win)
{
	win_ = std::clamp(win, 1, 16);
	head_ = 0;
	cnt_ = 0;
	memset(sum_, 0, sizeof(sum_));
	memset(buf_, 0, sizeof(buf_));
}

bool Avg::run(Frame &f, Pool &)
{
	if (!f.ok()) {
		return false;
	}
	int nch = static_cast<int>(f.len / sizeof(float));
	if (nch > 8) {
		nch = 8;
	}
	float *v = f.f32();

	for (int c = 0; c < nch; c++) {
		sum_[c] += v[c] - buf_[c][head_];
		buf_[c][head_] = v[c];
	}
	head_ = (head_ + 1) % win_;
	if (cnt_ < win_) {
		cnt_++;
	}
	for (int c = 0; c < nch; c++) {
		v[c] = sum_[c] / static_cast<float>(cnt_);
	}
	return true;
}

} // namespace zb
