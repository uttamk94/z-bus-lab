// SPDX-License-Identifier: Apache-2.0

#include <drivers/Max30105.h>

#include <errno.h>

#include <zephyr/kernel.h>

#include <log/Log.h>

namespace zb {
namespace {

enum Reg : uint8_t {
	R_WPTR = 0x04,
	R_RPTR = 0x06,
	R_DATA = 0x07,
	R_FIFO_CFG = 0x08,
	R_MODE = 0x09,
	R_SPO2_CFG = 0x0A,
	R_LED1 = 0x0B,
	R_LED2 = 0x0C,
	R_LED3 = 0x0D,
	R_MODE1 = 0x10,
	R_MODE2 = 0x11,
	R_ID = 0xFF,
};

uint32_t u24(const uint8_t *p)
{
	return ((static_cast<uint32_t>(p[0]) << 16) |
		(static_cast<uint32_t>(p[1]) << 8) | p[2]) & 0x3FFFFu;
}

} // namespace

Max30105::Max30105(I2c &bus) : bus_(bus)
{
	uint8_t id = 0;

	if (bus_.rd(R_ID, &id, 1) != 0) {
		Log::w("max30105", "no chip");
		return;
	}
	Log::i("max30105", "id %02x", id);
	if (id != 0x15) {
		Log::w("max30105", "bad id");
		return;
	}
	uint8_t v = 0x40;
	if (bus_.wr(R_MODE, &v, 1) != 0) {
		return;
	}
	k_msleep(2);
	v = 0x4F;
	if (bus_.wr(R_FIFO_CFG, &v, 1) != 0) {
		return;
	}
	v = 0x12;
	if (bus_.wr(R_MODE1, &v, 1) != 0) {
		return;
	}
	v = 0x03;
	if (bus_.wr(R_MODE2, &v, 1) != 0) {
		return;
	}
	v = 0x27;
	if (bus_.wr(R_SPO2_CFG, &v, 1) != 0) {
		return;
	}
	v = 0x24;
	if (bus_.wr(R_LED1, &v, 1) != 0 || bus_.wr(R_LED2, &v, 1) != 0) {
		return;
	}
	v = 0x1F;
	if (bus_.wr(R_LED3, &v, 1) != 0) {
		return;
	}
	v = 0x07;
	if (bus_.wr(R_MODE, &v, 1) != 0) {
		return;
	}
	ok_ = true;
}

bool Max30105::ok() const
{
	return ok_;
}

int Max30105::read(Sample &out)
{
	if (!ok_) {
		return -ENODEV;
	}
	uint8_t ptr[3] = {};
	int rc = bus_.rd(R_WPTR, ptr, sizeof(ptr));
	if (rc != 0) {
		return rc;
	}
	if (ptr[0] == ptr[2]) {
		return -EAGAIN;
	}
	uint8_t b[9] = {};
	rc = bus_.rd(R_DATA, b, sizeof(b));
	if (rc != 0) {
		return rc;
	}
	out.id = 3;
	out.n = 3;
	out.ts = k_uptime_get();
	out.v[0] = static_cast<float>(u24(&b[0]));
	out.v[1] = static_cast<float>(u24(&b[3]));
	out.v[2] = static_cast<float>(u24(&b[6]));
	return 0;
}

const char *Max30105::name() const
{
	return "max30105";
}

} // namespace zb
