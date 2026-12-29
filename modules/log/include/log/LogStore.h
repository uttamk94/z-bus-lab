// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>

#include <zephyr/fs/fcb.h>
#include <zephyr/storage/flash_map.h>

#include <interfaces/Frame.h>
#include <interfaces/ISvc.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Pool.h>
#include <platform/Thread.h>

namespace zb {

class Pool;

/** @brief Stored log entry header. */
struct Ent {
	uint32_t seq = 0;
	uint32_t ts = 0;
	uint8_t lvl = 0;
	uint8_t pad[3] = {};
};

/** @brief Attach store to log backend. */
void logBackAttach(class LogStore *s);

/** @brief Live log line callback (formatted text). */
using LiveCb = void (*)(const char *text, size_t len, uint8_t lvl, void *arg);

/** @brief Attach live log sink to log backend. */
void logLiveAttach(LiveCb cb, void *arg);

/** @brief Persistent log ring (FCB on log partition). */
class LogStore final : public ISvc {
public:
	/** @brief Store counters snapshot. */
	struct Stat {
		uint32_t count = 0;
		uint32_t appends = 0;
		uint32_t drops = 0;
		uint32_t lastSeq = 0;
		int freeSectors = 0;
	};

	using Cb = void (*)(const Ent &ent, const char *text, size_t len, void *arg);

	/** @brief Bind frame pool. */
	explicit LogStore(Pool &pool);

	/** @brief Init FCB on log partition. */
	int init() override;

	/** @brief Start writer thread. */
	int start() override;

	/** @brief Stop writer thread. */
	void stop() override;

	/** @brief Enqueue one line for storage. */
	bool push(const char *text, size_t len, uint8_t lvl);

	/** @brief Append line now (panic path). */
	int appendSync(const char *text, size_t len, uint8_t lvl);

	/** @brief Add dropped count. */
	void addDrop(uint32_t n);

	/** @brief Copy counters. */
	void stat(Stat &out);

	/** @brief Dump last n entries (n<=0 = all). */
	int dump(int n, Cb cb, void *arg);

	/** @brief Read entries from seq (maxCnt, 0 = all). */
	int readFrom(uint32_t seq, uint32_t maxCnt, Cb cb, void *arg);

	/** @brief Erase all entries. */
	int clear();

private:
	static void loop(void *arg);
	int appendEnt(const char *text, size_t len, uint8_t lvl);

	Pool &pool_;
	MsgQ<Frame> q_{32};
	Thread thr_;
	std::atomic<bool> run_{false};
	std::atomic<uint32_t> appends_{0};
	std::atomic<uint32_t> drops_{0};
	Mutex seqM_;
	uint32_t seqNext_ = 1;
	struct fcb fcb_{};
	struct flash_sector sects_[768];
	const struct flash_area *fa_ = nullptr;
	bool ready_ = false;
};

} // namespace zb
