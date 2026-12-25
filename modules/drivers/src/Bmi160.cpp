// SPDX-License-Identifier: Apache-2.0

#include <drivers/Bmi160.h>

#include <errno.h>
#include <string.h>

#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <log/Log.h>

namespace zb {
namespace {

Bmi160 *self_;

float toF(const struct sensor_value &v)
{
	return static_cast<float>(v.val1) + static_cast<float>(v.val2) * 1e-6f;
}

#ifdef CONFIG_SHELL
int cmd(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "read") != 0) {
		shell_print(sh, "usage: bmi160 read");
		return 0;
	}
	Sample s{};
	int rc = self_ != nullptr ? self_->read(s) : -ENODEV;
	if (rc != 0) {
		shell_error(sh, "read fail %d", rc);
		return 0;
	}
	shell_print(sh, "acc %.3f %.3f %.3f gyr %.3f %.3f %.3f temp %.2f",
		    static_cast<double>(s.v[0]), static_cast<double>(s.v[1]),
		    static_cast<double>(s.v[2]), static_cast<double>(s.v[3]),
		    static_cast<double>(s.v[4]), static_cast<double>(s.v[5]),
		    static_cast<double>(s.v[6]));
	return 0;
}
#endif

} // namespace

Bmi160::Bmi160(const device *dev, I2c &bus) : dev_(dev), bus_(bus)
{
	self_ = this;
	if (!ok()) {
		Log::w("bmi160", "not ready");
	}
}

bool Bmi160::ok() const
{
	return dev_ != nullptr && device_is_ready(dev_);
}

int Bmi160::read(Sample &out)
{
	if (!ok()) {
		return -ENODEV;
	}
	struct sensor_value acc[3] {};
	struct sensor_value gyr[3] {};
	struct sensor_value tmp {};

	Lock lk(bus_.lock());
	int rc = sensor_sample_fetch(dev_);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_ACCEL_X, &acc[0]);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_ACCEL_Y, &acc[1]);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_ACCEL_Z, &acc[2]);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_GYRO_X, &gyr[0]);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_GYRO_Y, &gyr[1]);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_GYRO_Z, &gyr[2]);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_DIE_TEMP, &tmp);
	if (rc != 0) {
		return rc;
	}
	out.id = 1;
	out.n = 7;
	out.ts = k_uptime_get();
	out.v[0] = toF(acc[0]);
	out.v[1] = toF(acc[1]);
	out.v[2] = toF(acc[2]);
	out.v[3] = toF(gyr[0]);
	out.v[4] = toF(gyr[1]);
	out.v[5] = toF(gyr[2]);
	out.v[6] = toF(tmp);
	return 0;
}

const char *Bmi160::name() const
{
	return "bmi160";
}

#ifdef CONFIG_SHELL
SHELL_CMD_REGISTER(bmi160, NULL, "bmi160 sensor", cmd);
#endif

} // namespace zb
