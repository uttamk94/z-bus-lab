// SPDX-License-Identifier: Apache-2.0

#include "App.h"

#include <errno.h>
#include <iostream>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <interfaces/Sample.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Thread.h>

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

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
		Lock lk(*c->m);
		*c->count += static_cast<int>(s.v[0]);
	}
}

} // namespace

int App::init()
{
	LOG_INF("init");
	return 0;
}

int App::start()
{
	Mutex m;
	MsgQ<Sample, 4> q;
	int count = 0;
	Ctx ctx{&q, &m, &count};
	Thread t;

	if (t.start(work, &ctx, 2048, 5) != 0) {
		LOG_ERR("thread start fail");
		return -EIO;
	}

	Sample s{};
	s.v[0] = 1.f;
	if (!q.put(s)) {
		LOG_ERR("msgq put fail");
		return -EIO;
	}

	t.join();
	LOG_INF("platform ok count=%d", count);
	std::cout << "Hello, C++ world!" << std::endl;
	return count == 1 ? 0 : -EIO;
}

} // namespace zb
