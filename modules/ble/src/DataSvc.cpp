// SPDX-License-Identifier: Apache-2.0

#include <ble/DataSvc.h>

#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/sys/byteorder.h>

#include <ble/BleConn.h>
#include <log/Log.h>
#include <services/Bus.h>

#define ZB_SVC_UUID BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef0)
#define ZB_DATA_UUID BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef1)

BT_GATT_SERVICE_DEFINE(dataSvc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(ZB_SVC_UUID)),
	BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(ZB_DATA_UUID), BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_NONE, nullptr, nullptr, nullptr),
	BT_GATT_CCC(zb::DataSvc::cfgChanged, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

namespace zb {

bool DataSvc::sub_ = false;

DataSvc::DataSvc(Bus *bus) : bus_(bus)
{
}

int DataSvc::init()
{
	if (bus_ != nullptr && !bus_->sub(q_)) {
		Log::w("ble", "data sub fail");
	}
	return 0;
}

int DataSvc::start()
{
	if (bus_ == nullptr) {
		return 0;
	}
	run_.store(true);
	int rc = thr_.start(loop, this, 2048, 7, "bdata");
	started_ = rc == 0;
	return rc;
}

void DataSvc::stop()
{
	if (!started_) {
		return;
	}
	run_.store(false);
	thr_.join();
	started_ = false;
}

uint32_t DataSvc::sent() const
{
	return sent_.load();
}

uint32_t DataSvc::dropped() const
{
	return drop_.load();
}

void DataSvc::cfgChanged(const struct bt_gatt_attr *attr, uint16_t value)
{
	(void)attr;
	sub_ = value == BT_GATT_CCC_NOTIFY;
	Log::i("ble", "data notify %s", sub_ ? "on" : "off");
}

void DataSvc::loop(void *arg)
{
	auto *self = static_cast<DataSvc *>(arg);

	while (self->run_.load()) {
		Frame f;
		if (!self->q_.get(f, 100)) {
			continue;
		}
		uint16_t total = static_cast<uint16_t>(10 + f.len);
		uint8_t buf[48] = {};
		struct bt_conn *conn = BleConn::conn();
		uint16_t room = conn != nullptr ? bt_gatt_get_mtu(conn) : 0;

		if (sub_ && conn != nullptr && total <= sizeof(buf) && room > 3 &&
		    total <= room - 3) {
			buf[0] = f.id;
			sys_put_le32(f.seq, buf + 1);
			sys_put_le32(static_cast<uint32_t>(f.ts), buf + 5);
			buf[9] = static_cast<uint8_t>(f.len);
			memcpy(buf + 10, f.u8(), f.len);
			if (bt_gatt_notify(conn, &dataSvc.attrs[2], buf, total) == 0) {
				self->sent_.fetch_add(1);
			} else {
				self->drop_.fetch_add(1);
			}
		} else {
			self->drop_.fetch_add(1);
		}
		f.dec();
	}
}

} // namespace zb
