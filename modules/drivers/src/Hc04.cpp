// SPDX-License-Identifier: Apache-2.0

#include <drivers/Hc04.h>

#include <errno.h>

#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>

#include <log/Log.h>

namespace zb {

Hc04::Hc04(const device *dev) : dev_(dev)
{
	if (!ok()) {
		Log::w("hc04", "not ready");
	}
}

bool Hc04::ok() const
{
	return dev_ != nullptr && device_is_ready(dev_);
}

int Hc04::read(Sample &out)
{
	if (!ok()) {
		return -ENODEV;
	}
	struct sensor_value dist {};

	int rc = sensor_sample_fetch(dev_);
	if (rc != 0) {
		return rc;
	}
	rc = sensor_channel_get(dev_, SENSOR_CHAN_DISTANCE, &dist);
	if (rc != 0) {
		return rc;
	}
	out.id = 4;
	out.n = 1;
	out.ts = k_uptime_get();
	out.v[0] = static_cast<float>(sensor_value_to_double(&dist));
	return 0;
}

const char *Hc04::name() const
{
	return "hc04";
}

} // namespace zb
