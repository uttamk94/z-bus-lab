// SPDX-License-Identifier: Apache-2.0

#include <services/Bus.h>

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <log/Log.h>

namespace zb {
namespace {

Bus *self_;

#ifdef CONFIG_SHELL
int cmd(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "stats") != 0 || self_ == nullptr) {
		shell_print(sh, "usage: bus stats");
		return 0;
	}
	Bus::Stat s{};
	self_->stat(s);
	shell_print(sh, "in=%u drop=%u subs=%d", s.in, s.drop, s.subs);
	for (int i = 0; i < s.subs; i++) {
		shell_print(sh, " sub%d drop=%u", i, s.subDrop[i]);
	}
	return 0;
}
#endif

} // namespace

Bus::Bus()
{
	self_ = this;
}

int Bus::init()
{
	return 0;
}

int Bus::start()
{
	run_.store(true);
	return thr_.start(loop, this, 2048, 6, "bus");
}

void Bus::stop()
{
	run_.store(false);
	thr_.join();
}

bool Bus::sub(MsgQ<Frame> &q, bool crit)
{
	if (nSub_ >= 4) {
		return false;
	}
	subs_[nSub_].q = &q;
	subs_[nSub_].crit = crit;
	nSub_++;
	return true;
}

bool Bus::pub(const Frame &f)
{
	Frame c = f;

	c.inc();
	if (!inQ_.put(c)) {
		c.dec();
		dropIn_.fetch_add(1);
		return false;
	}
	return true;
}

void Bus::stat(Stat &out) const
{
	out.in = inN_.load();
	out.drop = dropIn_.load();
	out.subs = static_cast<uint8_t>(nSub_);
	for (int i = 0; i < 4; i++) {
		out.subDrop[i] = subs_[i].drop.load();
	}
}

bool Bus::last(uint8_t id, Frame &out)
{
	if (id >= 8) {
		return false;
	}
	Lock lk(m_);
	if (!last_[id].ok()) {
		return false;
	}
	out = last_[id];
	out.inc();
	return true;
}

void Bus::loop(void *arg)
{
	auto *self = static_cast<Bus *>(arg);

	while (self->run_.load()) {
		Frame f;

		if (!self->inQ_.get(f, 100)) {
			continue;
		}
		self->inN_.fetch_add(1);
		if (f.id < 8) {
			Lock lk(self->m_);
			self->last_[f.id].dec();
			self->last_[f.id] = f;
			f.inc();
		}
		for (int i = 0; i < self->nSub_; i++) {
			Frame c = f;

			c.inc();
			if (!self->subs_[i].q->put(c)) {
				c.dec();
				self->subs_[i].drop.fetch_add(1);
			}
		}
		f.dec();
	}
}

#ifdef CONFIG_SHELL
SHELL_CMD_REGISTER(bus, NULL, "sensor bus", cmd);
#endif

} // namespace zb
