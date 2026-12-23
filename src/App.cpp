// SPDX-License-Identifier: Apache-2.0

#include "App.h"

#include <errno.h>
#include <iostream>

#include <zephyr/kernel.h>

#include <interfaces/Sample.h>
#include <log/Log.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Thread.h>

namespace zb {
namespace {

struct Ctx {
	MsgQ<Sample, 4> *q;
	Mutex *m;
	int *count;
};

void work(void *arg)
{
	auto *c = static_cast<Ctx *>(arg);
	Sample s{};

	if (c->q->get(s)) {
		Log::i("app", "worker run");
		Lock lk(*c->m);
		*c->count += static_cast<int>(s.v[0]);
	}
}

} // namespace

int App::init()
{
	Log::i("app", "init");
	return 0;
}

int App::start()
{
	Mutex m;
	MsgQ<Sample, 4> q;
	int count = 0;
	Ctx ctx{&q, &m, &count};
	Thread t;

	if (t.start(work, &ctx, 2048, 5, "test") != 0) {
		Log::e("app", "thread start fail");
		return -EIO;
	}

	Sample s{};
	s.v[0] = 1.f;
	if (!q.put(s)) {
		Log::e("app", "msgq put fail");
		return -EIO;
	}

	t.join();
	Log::d("app", "dbg test");
	Log::i("app", "platform ok count=%d", count);
	std::cout << "Hello, C++ world!" << std::endl;
	return count == 1 ? 0 : -EIO;
}

} // namespace zb
