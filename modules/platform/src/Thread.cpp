// SPDX-License-Identifier: Apache-2.0

#include <platform/Thread.h>

#include <errno.h>
#include <new>

namespace zb {

Thread::Thread() = default;

Thread::~Thread()
{
	delete[] stack_;
}

void Thread::entry(void *p1, void *, void *)
{
	auto *self = static_cast<Thread *>(p1);
	self->fn_(self->arg_);
}

int Thread::start(Fn fn, void *arg, uint32_t stackSize, int prio, const char *name)
{
	delete[] stack_;
	stack_ = new (std::nothrow) k_thread_stack_t[K_THREAD_STACK_LEN(stackSize)];
	if (stack_ == nullptr) {
		return -ENOMEM;
	}
	fn_ = fn;
	arg_ = arg;
	k_tid_t tid = k_thread_create(&thr_, stack_, stackSize, entry, this, nullptr,
				      nullptr, prio, 0, K_NO_WAIT);
	if (tid == nullptr) {
		delete[] stack_;
		stack_ = nullptr;
		return -EIO;
	}
#ifdef CONFIG_THREAD_NAME
	k_thread_name_set(&thr_, name);
#endif
	return 0;
}

int Thread::join()
{
	return k_thread_join(&thr_, K_FOREVER);
}

} // namespace zb
