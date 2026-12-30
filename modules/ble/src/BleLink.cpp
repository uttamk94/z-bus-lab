// SPDX-License-Identifier: Apache-2.0

#include <ble/BleLink.h>

#include <errno.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/settings/settings.h>

#include <ble/BleAdv.h>
#include <ble/BleConn.h>
#include <log/Log.h>

namespace zb {

BleLink::BleLink(Bus *bus, Pool *pool, LogStore *store, IWifi *wifi)
	: data_(bus), log_(pool, store), wsvc_(wifi)
{
}

int BleLink::init()
{
	int rc = bt_enable(nullptr);
	if (rc != 0) {
		Log::e("ble", "bt enable fail %d", rc);
		return rc;
	}
	rc = settings_load();
	if (rc != 0) {
		Log::w("ble", "settings load fail %d", rc);
	}
#ifdef CONFIG_BT_BAS
	bt_bas_set_battery_level(100);
#endif
	BleConn::init();
	data_.init();
	log_.init();
	wsvc_.init();
	Log::i("ble", "stack ok");
	return 0;
}

int BleLink::start()
{
	int rc = BleAdv::start();
	if (rc != 0) {
		return rc;
	}
	rc = data_.start();
	if (rc == 0) {
		rc = log_.start();
	}
	return rc;
}

void BleLink::stop()
{
	data_.stop();
	log_.stop();
	BleAdv::stop();
	BleConn::drop();
}

bool BleLink::up()
{
	return BleConn::up();
}

bool BleLink::advOn() const
{
	return BleAdv::on();
}

uint32_t BleLink::dataSent() const
{
	return data_.sent();
}

uint32_t BleLink::dataDrop() const
{
	return data_.dropped();
}

uint32_t BleLink::liveSent() const
{
	return log_.liveSent();
}

uint32_t BleLink::liveDrop() const
{
	return log_.liveDrop();
}

uint32_t BleLink::fileSent() const
{
	return log_.fileSent();
}

int BleLink::send(const uint8_t *data, uint16_t len)
{
	(void)data;
	(void)len;
	return -ENOSYS;
}

} // namespace zb
