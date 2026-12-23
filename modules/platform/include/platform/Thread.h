// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

#include <zephyr/kernel.h>

namespace zb {

/** @brief Owning Zephyr thread wrapper. */
class Thread {
public:
	using Fn = void (*)(void *);

	/** @brief Create wrapper. */
	Thread();

	/** @brief Free stack (join first). */
	~Thread();

	Thread(const Thread &) = delete;
	Thread &operator=(const Thread &) = delete;

	/** @brief Allocate stack and start thread. */
	int start(Fn fn, void *arg, uint32_t stackSize, int prio, const char *name = "zb");

	/** @brief Join thread. */
	int join();

private:
	static void entry(void *, void *, void *);

	k_thread thr_{};
	k_thread_stack_t *stack_ = nullptr;
	Fn fn_ = nullptr;
	void *arg_ = nullptr;
};

} // namespace zb
