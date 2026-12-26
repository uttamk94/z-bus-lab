// SPDX-License-Identifier: Apache-2.0

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <interfaces/Frame.h>
#include <platform/Pool.h>
#include <services/Bus.h>
#include <services/FilterSvc.h>
#include <shell/Reg.h>

namespace zb {
namespace {

uint32_t seq_;

bool inject(int cnt)
{
	if (Reg::bus == nullptr || Reg::pool == nullptr) {
		return false;
	}
	for (int i = 0; i < cnt; i++) {
		Frame f = Reg::pool->alloc();
		if (!f.ok()) {
			return false;
		}
		f.id = 1;
		f.seq = seq_++;
		f.ts = k_uptime_get();
		f.len = 7 * sizeof(float);
		float *v = f.f32();
		for (int c = 0; c < 7; c++) {
			v[c] = static_cast<float>(i + c * 10);
		}
		v[2] = 9.81f;
		Reg::bus->pub(f);
		f.dec();
	}
	return true;
}

int cmdBus(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "stats") != 0 || Reg::bus == nullptr) {
		shell_print(sh, "usage: bus stats");
		return 0;
	}
	Bus::Stat s{};
	Reg::bus->stat(s);
	shell_print(sh, "in=%u drop=%u subs=%d", s.in, s.drop, s.subs);
	for (int i = 0; i < s.subs; i++) {
		shell_print(sh, " sub%d drop=%u", i, s.subDrop[i]);
	}
	return 0;
}

int cmdPoll(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "inject") != 0) {
		shell_print(sh, "usage: poll inject");
		return 0;
	}
	shell_print(sh, inject(8) ? "injected 8" : "inject fail");
	return 0;
}

int cmdFilter(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "stats") != 0 || Reg::filter == nullptr) {
		shell_print(sh, "usage: filter stats");
		return 0;
	}
	int in = 0;
	int out = 0;
	int drop = 0;
	Reg::filter->stat(in, out, drop);
	shell_print(sh, "in=%d out=%d drop=%d", in, out, drop);
	Frame f;
	if (Reg::filter->lastOut(f)) {
		shell_print(sh, "last v0=%.2f v6=%.2f seq=%u",
			    static_cast<double>(f.f32()[0]),
			    static_cast<double>(f.f32()[6]), f.seq);
		f.dec();
	}
	return 0;
}

} // namespace

#ifdef CONFIG_SHELL
SHELL_CMD_REGISTER(bus, NULL, "sensor bus", cmdBus);
SHELL_CMD_REGISTER(poll, NULL, "frame producer", cmdPoll);
SHELL_CMD_REGISTER(filter, NULL, "filter service", cmdFilter);
#endif

} // namespace zb
