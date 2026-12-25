// SPDX-License-Identifier: Apache-2.0

#include <drivers/Bmi280.h>

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <log/Log.h>

namespace zb {
namespace {

enum Reg : uint8_t {
	R_ID = 0x00,
	R_ACC = 0x12,
	R_TMP = 0x22,
	R_ACC_CONF = 0x40,
	R_ACC_RNG = 0x41,
	R_GYR_CONF = 0x42,
	R_GYR_RNG = 0x43,
	R_PWR = 0x7D,
	R_CMD = 0x7E,
};

Bmi280 *self_;

int16_t s16(const uint8_t *p)
{
	return static_cast<int16_t>(static_cast<uint16_t>(p[0]) |
				    (static_cast<uint16_t>(p[1]) << 8));
}

float accF(int16_t raw)
{
	return static_cast<float>(raw) * (4.f * 9.80665f / 32768.f);
}

float gyrF(int16_t raw)
{
	return static_cast<float>(raw) * (8.72665f / 32768.f);
}

#ifdef CONFIG_SHELL
int cmd(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "read") != 0) {
		shell_print(sh, "usage: bmi280 read");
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

Bmi280::Bmi280(I2c &bus) : bus_(bus)
{
	self_ = this;
	uint8_t id = 0;

	if (bus_.rd(R_ID, &id, 1) != 0) {
		Log::w("bmi280", "no chip");
		return;
	}
	Log::i("bmi280", "id %02x", id);
	if (id != 0x24) {
		Log::w("bmi280", "bad id");
		return;
	}
	uint8_t rst = 0xB6;
	if (bus_.wr(R_CMD, &rst, 1) != 0) {
		return;
	}
	k_msleep(2);
	uint8_t conf = 0xA7;
	uint8_t accRng = 0x01;
	uint8_t gyrRng = 0x02;
	uint8_t pwr = 0x1C;

	if (bus_.wr(R_ACC_CONF, &conf, 1) != 0 || bus_.wr(R_ACC_RNG, &accRng, 1) != 0 ||
	    bus_.wr(R_GYR_CONF, &conf, 1) != 0 || bus_.wr(R_GYR_RNG, &gyrRng, 1) != 0 ||
	    bus_.wr(R_PWR, &pwr, 1) != 0) {
		Log::w("bmi280", "config fail");
		return;
	}
	ok_ = true;
}

bool Bmi280::ok() const
{
	return ok_;
}

int Bmi280::read(Sample &out)
{
	if (!ok_) {
		return -ENODEV;
	}
	uint8_t b[18] = {};
	int rc = bus_.rd(R_ACC, b, sizeof(b));
	if (rc != 0) {
		return rc;
	}
	out.id = 2;
	out.n = 7;
	out.ts = k_uptime_get();
	out.v[0] = accF(s16(&b[0]));
	out.v[1] = accF(s16(&b[2]));
	out.v[2] = accF(s16(&b[4]));
	out.v[3] = gyrF(s16(&b[6]));
	out.v[4] = gyrF(s16(&b[8]));
	out.v[5] = gyrF(s16(&b[10]));
	int32_t traw = (static_cast<int32_t>(b[17] & 0x0F) << 8) | b[16];
	if (traw > 2047) {
		traw -= 4096;
	}
	out.v[6] = 23.875f + static_cast<float>(traw) * (396.8f / 4096.f);
	return 0;
}

const char *Bmi280::name() const
{
	return "bmi280";
}

#ifdef CONFIG_SHELL
SHELL_CMD_REGISTER(bmi280, NULL, "bmi280 sensor", cmd);
#endif

} // namespace zb
