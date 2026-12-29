// SPDX-License-Identifier: Apache-2.0

#include <ble/BleAdv.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/uuid.h>

#include <ble/BleConn.h>
#include <log/Log.h>

namespace zb {
namespace {

const uint8_t kFlags = BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR;
const uint16_t kUuids[] = {BT_UUID_DIS_VAL, BT_UUID_BAS_VAL};
const struct bt_data kAd[] = {
	{BT_DATA_FLAGS, sizeof(kFlags), &kFlags},
	{BT_DATA_UUID16_ALL, sizeof(kUuids), reinterpret_cast<const uint8_t *>(kUuids)},
};
const struct bt_data kSd[] = {
	{BT_DATA_NAME_COMPLETE, sizeof(CONFIG_BT_DEVICE_NAME) - 1,
	 reinterpret_cast<const uint8_t *>(CONFIG_BT_DEVICE_NAME)},
};

} // namespace

bool BleAdv::on_ = false;
bool BleAdv::workInit_ = false;
struct k_work_delayable BleAdv::work_ = {};

int BleAdv::start()
{
	if (on_) {
		return 0;
	}
	int rc = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, kAd, ARRAY_SIZE(kAd), kSd,
				 ARRAY_SIZE(kSd));
	if (rc != 0) {
		Log::w("ble", "adv start fail %d", rc);
		return rc;
	}
	on_ = true;
	Log::i("ble", "advertising on");
	return 0;
}

void BleAdv::stop()
{
	if (!on_) {
		return;
	}
	bt_le_adv_stop();
	on_ = false;
	Log::i("ble", "advertising off");
}

bool BleAdv::on()
{
	return on_;
}

void BleAdv::noteConn()
{
	on_ = false;
}

void BleAdv::restartDeferred()
{
	if (!workInit_) {
		k_work_init_delayable(&work_, retry);
		workInit_ = true;
	}
	k_work_reschedule(&work_, K_MSEC(200));
}

void BleAdv::retry(struct k_work *w)
{
	(void)w;
	if (BleConn::up()) {
		return;
	}
	if (start() != 0) {
		k_work_reschedule(&work_, K_MSEC(500));
	}
}

} // namespace zb
