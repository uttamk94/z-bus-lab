// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include <interfaces/Frame.h>
#include <interfaces/IStep.h>
#include <interfaces/ISvc.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Pool.h>
#include <platform/Thread.h>

namespace zb {

/** @brief DSP chain feature service. */
class FilterSvc final : public ISvc {
public:
	/** @brief Bind in/out queues, pool, window. */
	FilterSvc(MsgQ<Frame> &in, MsgQ<Frame> &out, Pool &pool, int win);

	/** @brief Init service. */
	int init() override;

	/** @brief Start service thread. */
	int start() override;

	/** @brief Stop service thread. */
	void stop() override;

	/** @brief Copy counters (in, out, drop). */
	void stat(int &in, int &out, int &drop) const;

	/** @brief Copy last output frame. */
	bool lastOut(Frame &out);

	/** @brief Set average window. */
	void setWin(int win);

private:
	static void loop(void *arg);
	void saveLast(Frame &slot, const Frame &f);

	MsgQ<Frame> &in_;
	MsgQ<Frame> &out_;
	Pool &pool_;
	int win_;
	std::vector<std::unique_ptr<IStep>> steps_;
	Thread thr_;
	std::atomic<bool> run_{false};
	std::atomic<uint32_t> inN_{0};
	std::atomic<uint32_t> outN_{0};
	std::atomic<uint32_t> dropN_{0};
	Mutex m_;
	Frame lastIn_{};
	Frame lastOut_{};
};

} // namespace zb
