// SPDX-License-Identifier: Apache-2.0

#include <ble/LogSvc.h>

#include <stdio.h>
#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>

#include <ble/BleConn.h>
#include <log/Log.h>
#include <log/LogStore.h>
#include <platform/Pool.h>

#define ZB_SVC_UUID_L BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef2)
#define ZB_LOG_UUID BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef3)
#define ZB_CTRL_UUID BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef4)
#define ZB_FILE_UUID BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef5)

BT_GATT_SERVICE_DEFINE(logSvc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(ZB_SVC_UUID_L)),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(ZB_LOG_UUID), BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_NONE, nullptr, nullptr, nullptr),
	BT_GATT_CCC(zb::LogSvc::liveCfg, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(ZB_CTRL_UUID),
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
			       BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
			       zb::LogSvc::ctrlRead, zb::LogSvc::ctrlWrite, nullptr),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(ZB_FILE_UUID), BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_NONE, nullptr, nullptr, nullptr),
	BT_GATT_CCC(zb::LogSvc::fileCfg, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

namespace zb {

bool LogSvc::liveOn_ = false;
bool LogSvc::liveSub_ = false;
bool LogSvc::fileSub_ = false;
LogSvc *LogSvc::inst_ = nullptr;

LogSvc::LogSvc(Pool *pool, LogStore *store) : pool_(pool), store_(store)
{
}

int LogSvc::init()
{
	inst_ = this;
	if (pool_ != nullptr) {
		logLiveAttach(onLive, this);
	}
	return 0;
}

int LogSvc::start()
{
	if (pool_ == nullptr && store_ == nullptr) {
		return 0;
	}
	run_.store(true);
	int rc = thr_.start(loop, this, 2560, 7, "blog");
	started_ = rc == 0;
	return rc;
}

void LogSvc::stop()
{
	if (!started_) {
		return;
	}
	run_.store(false);
	thr_.join();
	started_ = false;
}

uint32_t LogSvc::liveSent() const
{
	return liveSent_.load();
}

uint32_t LogSvc::liveDrop() const
{
	return liveDrop_.load();
}

uint32_t LogSvc::fileSent() const
{
	return fileSent_.load();
}

void LogSvc::liveCfg(const struct bt_gatt_attr *attr, uint16_t value)
{
	(void)attr;
	liveSub_ = value == BT_GATT_CCC_NOTIFY;
	Log::i("ble", "log notify %s", liveSub_ ? "on" : "off");
}

void LogSvc::fileCfg(const struct bt_gatt_attr *attr, uint16_t value)
{
	(void)attr;
	fileSub_ = value == BT_GATT_CCC_NOTIFY;
	Log::i("ble", "file notify %s", fileSub_ ? "on" : "off");
}

ssize_t LogSvc::ctrlRead(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			 void *buf, uint16_t len, uint16_t offset)
{
	(void)conn;
	(void)attr;
	if (offset > 0 || inst_ == nullptr) {
		return 0;
	}
	uint8_t out[23] = {};
	uint32_t lastSeq = 0;
	uint32_t count = 0;

	if (inst_->store_ != nullptr) {
		LogStore::Stat s{};
		inst_->store_->stat(s);
		lastSeq = s.lastSeq;
		count = s.count;
	}
	out[0] = liveOn_ ? 1 : 0;
	out[1] = liveSub_ ? 1 : 0;
	out[2] = fileSub_ ? 1 : 0;
	sys_put_le32(lastSeq, out + 3);
	sys_put_le32(count, out + 7);
	sys_put_le32(inst_->liveSent_.load(), out + 11);
	sys_put_le32(inst_->liveDrop_.load(), out + 15);
	sys_put_le32(inst_->fileSent_.load(), out + 19);
	uint16_t n = len < sizeof(out) ? len : static_cast<uint16_t>(sizeof(out));

	memcpy(buf, out, n);
	return n;
}

ssize_t LogSvc::ctrlWrite(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			  const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	(void)conn;
	(void)attr;
	(void)flags;
	if (offset != 0 || len == 0 || inst_ == nullptr) {
		return len;
	}
	const uint8_t *p = static_cast<const uint8_t *>(buf);

	if (p[0] == 1) {
		liveOn_ = true;
	} else if (p[0] == 0) {
		liveOn_ = false;
	} else if (p[0] == 2 && len >= 7) {
		inst_->fileSeq_.store(sys_get_le32(p + 1));
		inst_->fileCnt_.store(sys_get_le16(p + 5));
		inst_->filePend_.store(true);
	}
	return len;
}

void LogSvc::onLive(const char *text, size_t len, uint8_t lvl, void *arg)
{
	(void)lvl;
	auto *self = static_cast<LogSvc *>(arg);

	if (!liveOn_ || !liveSub_ || self->pool_ == nullptr) {
		return;
	}
	Frame f = self->pool_->alloc();
	if (!f.ok()) {
		self->liveDrop_.fetch_add(1);
		return;
	}
	size_t n = len < 250 ? len : 250;

	memcpy(f.u8(), text, n);
	f.len = static_cast<uint16_t>(n);
	f.id = 0;
	f.inc();
	if (self->liveQ_.put(f)) {
		f.dec();
	} else {
		f.dec();
		f.dec();
		self->liveDrop_.fetch_add(1);
	}
}

void LogSvc::fileThunk(const Ent &ent, const char *text, size_t len, void *arg)
{
	auto *self = static_cast<LogSvc *>(arg);
	struct bt_conn *conn = BleConn::conn();
	char buf[248] = {};
	int n = snprintf(buf, sizeof(buf), "[%u] %.*s", ent.seq, static_cast<int>(len), text);

	if (n <= 0 || conn == nullptr || !fileSub_) {
		return;
	}
	uint16_t room = bt_gatt_get_mtu(conn);
	uint16_t cap = room > 3 ? static_cast<uint16_t>(room - 3) : 20;

	if (n > cap) {
		n = cap;
	}
	if (bt_gatt_notify(conn, &logSvc.attrs[7], buf, static_cast<uint16_t>(n)) == 0) {
		self->fileSent_.fetch_add(1);
	} else {
		k_msleep(30);
		if (bt_gatt_notify(conn, &logSvc.attrs[7], buf, static_cast<uint16_t>(n)) == 0) {
			self->fileSent_.fetch_add(1);
		}
	}
	k_msleep(15);
}

void LogSvc::doFile()
{
	struct bt_conn *conn = BleConn::conn();

	if (store_ == nullptr || conn == nullptr || !fileSub_) {
		return;
	}
	(void)store_->readFrom(fileSeq_.load(), fileCnt_.load(), fileThunk, this);
}

void LogSvc::loop(void *arg)
{
	auto *self = static_cast<LogSvc *>(arg);

	while (self->run_.load()) {
		if (self->filePend_.exchange(false)) {
			self->doFile();
			continue;
		}
		Frame f;
		if (!self->liveQ_.get(f, 100)) {
			continue;
		}
		struct bt_conn *conn = BleConn::conn();
		uint16_t room = conn != nullptr ? bt_gatt_get_mtu(conn) : 0;
		uint16_t cap = room > 3 ? static_cast<uint16_t>(room - 3) : 20;
		uint16_t n = f.len > cap ? cap : f.len;

		if (liveOn_ && liveSub_ && conn != nullptr) {
			if (bt_gatt_notify(conn, &logSvc.attrs[2], f.u8(), n) == 0) {
				self->liveSent_.fetch_add(1);
			} else {
				self->liveDrop_.fetch_add(1);
			}
		} else {
			self->liveDrop_.fetch_add(1);
		}
		f.dec();
	}
}

} // namespace zb
