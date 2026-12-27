// SPDX-License-Identifier: Apache-2.0

#include <services/FilterSvc.h>

#include <errno.h>

#include <zephyr/autoconf.h>
#include <zephyr/kernel.h>

#include <log/Log.h>

#ifdef CONFIG_APP_DSP
#include <dsp/Avg.h>
#endif

namespace zb {

FilterSvc::FilterSvc(MsgQ<Frame> &in, MsgQ<Frame> &out, Pool &pool, int win)
	: in_(in), out_(out), pool_(pool), win_(win)
{
}

int FilterSvc::init()
{
#ifdef CONFIG_APP_DSP
	steps_.push_back(std::make_unique<Avg>(win_));
#endif
	return 0;
}

void FilterSvc::setWin(int win)
{
	win_ = win;
#ifdef CONFIG_APP_DSP
	if (!steps_.empty()) {
		static_cast<Avg *>(steps_[0].get())->setWin(win);
	}
#endif
}

int FilterSvc::start()
{
	run_.store(true);
	return thr_.start(loop, this, 2048, 6, "filter");
}

void FilterSvc::stop()
{
	run_.store(false);
	thr_.join();
}

void FilterSvc::stat(int &in, int &out, int &drop) const
{
	in = static_cast<int>(inN_.load());
	out = static_cast<int>(outN_.load());
	drop = static_cast<int>(dropN_.load());
}

bool FilterSvc::lastOut(Frame &out)
{
	Lock lk(m_);
	if (!lastOut_.ok()) {
		return false;
	}
	out = lastOut_;
	out.inc();
	return true;
}

void FilterSvc::saveLast(Frame &slot, const Frame &f)
{
	Lock lk(m_);
	slot.dec();
	slot = f;
	f.inc();
}

void FilterSvc::loop(void *arg)
{
	auto *self = static_cast<FilterSvc *>(arg);

	while (self->run_.load()) {
		Frame f;

		if (!self->in_.get(f, 100)) {
			continue;
		}
		self->inN_.fetch_add(1);
		self->saveLast(self->lastIn_, f);
		bool ok = true;
		for (auto &st : self->steps_) {
			ok = st->run(f, self->pool_);
			if (!ok) {
				break;
			}
		}
		if (!ok) {
			f.dec();
			continue;
		}
		f.inc();
		if (!self->out_.put(f)) {
			f.dec();
			self->dropN_.fetch_add(1);
			f.dec();
			continue;
		}
		self->saveLast(self->lastOut_, f);
		self->outN_.fetch_add(1);
		f.dec();
	}
}

} // namespace zb
