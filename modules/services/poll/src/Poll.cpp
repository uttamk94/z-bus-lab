// SPDX-License-Identifier: Apache-2.0

#include <services/Poll.h>

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <log/Log.h>

namespace zb {
namespace {

Poll *self_;

#ifdef CONFIG_SHELL
int cmd(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "inject") != 0 || self_ == nullptr) {
		shell_print(sh, "usage: poll inject");
		return 0;
	}
	shell_print(sh, self_->inject(8) ? "injected 8" : "inject fail");
	return 0;
}
#endif

} // namespace

Poll::Poll(Bus &bus, Pool &pool) : bus_(bus), pool_(pool)
{
	self_ = this;
}

int Poll::init()
{
	return 0;
}

int Poll::start()
{
	run_.store(true);
	return thr_.start(loop, this, 2048, 6, "poll");
}

void Poll::stop()
{
	run_.store(false);
	thr_.join();
}

void Poll::loop(void *arg)
{
	auto *self = static_cast<Poll *>(arg);

	while (self->run_.load()) {
		k_msleep(100);
	}
}

bool Poll::inject(int cnt)
{
	for (int i = 0; i < cnt; i++) {
		Frame f = pool_.alloc();
		if (!f.ok()) {
			return false;
		}
		f.id = 1;
		f.seq = seq_.fetch_add(1);
		f.ts = k_uptime_get();
		f.len = 7 * sizeof(float);
		float *v = f.f32();
		for (int c = 0; c < 7; c++) {
			v[c] = static_cast<float>(i + c * 10);
		}
		v[2] = 9.81f;
		bus_.pub(f);
		f.dec();
	}
	return true;
}

#ifdef CONFIG_SHELL
SHELL_CMD_REGISTER(poll, NULL, "frame producer", cmd);
#endif

} // namespace zb
