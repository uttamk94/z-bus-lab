// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>

#include <zephyr/bluetooth/gatt.h>

#include <interfaces/Frame.h>
#include <interfaces/ISvc.h>
#include <platform/MsgQ.h>
#include <platform/Thread.h>

namespace zb {

class Pool;
class LogStore;
struct Ent;

/** @brief BLE log service (live stream + stored transfer). */
class LogSvc final : public ISvc {
public:
	/** @brief Live CCCD change callback. */
	static void liveCfg(const struct bt_gatt_attr *attr, uint16_t value);

	/** @brief File CCCD change callback. */
	static void fileCfg(const struct bt_gatt_attr *attr, uint16_t value);

	/** @brief Control characteristic read. */
	static ssize_t ctrlRead(struct bt_conn *conn, const struct bt_gatt_attr *attr,
				void *buf, uint16_t len, uint16_t offset);

	/** @brief Control characteristic write. */
	static ssize_t ctrlWrite(struct bt_conn *conn, const struct bt_gatt_attr *attr,
				 const void *buf, uint16_t len, uint16_t offset, uint8_t flags);

	/** @brief Bind pool and store (nullable). */
	LogSvc(Pool *pool, LogStore *store);

	/** @brief Attach live log sink. */
	int init() override;

	/** @brief Start stream thread. */
	int start() override;

	/** @brief Stop stream thread. */
	void stop() override;

	/** @brief Live lines sent. */
	uint32_t liveSent() const;

	/** @brief Live lines dropped. */
	uint32_t liveDrop() const;

	/** @brief File lines sent. */
	uint32_t fileSent() const;

private:
	/** @brief Live log sink callback. */
	static void onLive(const char *text, size_t len, uint8_t lvl, void *arg);

	/** @brief Stored entry transfer callback. */
	static void fileThunk(const Ent &ent, const char *text, size_t len, void *arg);

	/** @brief Stream thread body. */
	static void loop(void *arg);

	/** @brief Send requested stored range. */
	void doFile();

	Pool *pool_ = nullptr;
	LogStore *store_ = nullptr;
	MsgQ<Frame> liveQ_{16};
	Thread thr_;
	std::atomic<bool> run_{false};
	std::atomic<uint32_t> liveSent_{0};
	std::atomic<uint32_t> liveDrop_{0};
	std::atomic<uint32_t> fileSent_{0};
	std::atomic<uint32_t> fileSeq_{0};
	std::atomic<uint32_t> fileCnt_{0};
	std::atomic<bool> filePend_{false};
	bool started_ = false;
	static bool liveOn_;
	static bool liveSub_;
	static bool fileSub_;
	static LogSvc *inst_;
};

} // namespace zb
