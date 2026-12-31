// SPDX-License-Identifier: Apache-2.0

#include <drivers/Max30105.h>

#include <errno.h>

#include <zephyr/kernel.h>

#include <log/Log.h>

namespace zb {
namespace {

enum Reg : uint8_t {
	R_WPTR = 0x04,
	R_OVF = 0x05,
	R_RPTR = 0x06,
	R_DATA = 0x07,
	R_FIFO_CFG = 0x08,
	R_MODE = 0x09,
	R_SPO2_CFG = 0x0A,
	R_LED1_PA = 0x0C,
	R_LED2_PA = 0x0D,
	R_LED3_PA = 0x0E,
	R_PROX_PA = 0x10,
	R_MULTI1 = 0x11,
	R_MULTI2 = 0x12,
	R_PART_ID = 0xFF,
};

constexpr uint8_t kPartId = 0x15;
constexpr uint8_t kModeReset = 0x40;
constexpr uint8_t kModeMulti = 0x07;
// 4-sample average, FIFO rollover, almost-full at 15.
constexpr uint8_t kFifoCfg = 0x40 | 0x10 | 0x0F;
// 4096 nA ADC range, 400 sps, 411 us pulse width (18-bit).
constexpr uint8_t kSpo2Cfg = 0x20 | 0x0C | 0x03;
constexpr uint8_t kLedRed = 0x24;
constexpr uint8_t kLedIr = 0x24;
constexpr uint8_t kLedGreen = 0x1F;
constexpr uint8_t kLedProx = 0x1F;
// Slot order IR, red, green (matches decode order below).
constexpr uint8_t kMulti1 = (1u << 4) | 2u;
constexpr uint8_t kMulti2 = 3u;

uint32_t u24(const uint8_t *p)
{
	return ((static_cast<uint32_t>(p[0]) << 16) |
		(static_cast<uint32_t>(p[1]) << 8) | p[2]) & 0x3FFFFu;
}

} // namespace

Max30105::Max30105(I2c &bus) : bus_(bus)
{
	uint8_t id = 0;

	if (bus_.rd(R_PART_ID, &id, 1) != 0) {
		Log::w("max30105", "no chip");
		return;
	}
	Log::i("max30105", "id %02x", id);
	if (id != kPartId) {
		Log::w("max30105", "bad id");
		return;
	}
	uint8_t v = kModeReset;
	if (bus_.wr(R_MODE, &v, 1) != 0) {
		Log::w("max30105", "reset fail");
		return;
	}
	bool cleared = false;

	for (int i = 0; i < 100; i++) {
		if (bus_.rd(R_MODE, &v, 1) != 0) {
			break;
		}
		if ((v & kModeReset) == 0) {
			cleared = true;
			break;
		}
		k_msleep(1);
	}
	if (!cleared) {
		Log::w("max30105", "reset timeout");
		return;
	}
	auto wr = [&](uint8_t reg, uint8_t val) {
		return bus_.wr(reg, &val, 1) == 0;
	};
	bool ok = wr(R_FIFO_CFG, kFifoCfg) && wr(R_SPO2_CFG, kSpo2Cfg) &&
		  wr(R_LED1_PA, kLedRed) && wr(R_LED2_PA, kLedIr) &&
		  wr(R_LED3_PA, kLedGreen) && wr(R_PROX_PA, kLedProx) &&
		  wr(R_MULTI1, kMulti1) && wr(R_MULTI2, kMulti2) &&
		  wr(R_WPTR, 0) && wr(R_OVF, 0) && wr(R_RPTR, 0);
	if (!ok || !wr(R_MODE, kModeMulti)) {
		Log::w("max30105", "config fail");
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
