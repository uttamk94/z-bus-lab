// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>

#include <interfaces/Frame.h>
#include <interfaces/ISvc.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Thread.h>

namespace zb {

/** @brief Frame fan-out distributor. */
class Bus final : public ISvc {
public:
	/** @brief Bus counters snapshot. */
	struct Stat {
		uint32_t in = 0;
		uint32_t drop = 0;
		uint32_t subDrop[4] = {};
		uint8_t subs = 0;
	};

	/** @brief Create bus. */
	Bus();

	/** @brief Init bus. */
	int init() override;

	/** @brief Start distributor thread. */
	int start() override;

	/** @brief Stop distributor thread. */
	void stop() override;

	/** @brief Subscribe queue (crit = lossless, enforced Phase 3). */
	bool sub(MsgQ<Frame> &q, bool crit = false);

	/** @brief Publish frame to all subs. */
	bool pub(const Frame &f);

	/** @brief Copy counters. */
	void stat(Stat &out) const;

	/** @brief Get last frame by sensor id. */
	bool last(uint8_t id, Frame &out);

private:
	static void loop(void *arg);

	struct Sub {
		MsgQ<Frame> *q = nullptr;
		bool crit = false;
		std::atomic<uint32_t> drop{0};
	};

	MsgQ<Frame> inQ_{32};
	Thread thr_;
	std::atomic<bool> run_{false};
	Sub subs_[4];
	int nSub_ = 0;
	std::atomic<uint32_t> inN_{0};
	std::atomic<uint32_t> dropIn_{0};
	Mutex m_;
	Frame last_[8];
};

} // namespace zb
