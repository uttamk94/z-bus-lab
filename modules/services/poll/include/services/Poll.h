// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>

#include <interfaces/ISvc.h>
#include <platform/Pool.h>
#include <platform/Thread.h>
#include <services/Bus.h>

namespace zb {

/** @brief Frame producer (fake injector now, sensors later). */
class Poll final : public ISvc {
public:
	/** @brief Bind bus and pool. */
	Poll(Bus &bus, Pool &pool);

	/** @brief Init producer. */
	int init() override;

	/** @brief Start producer thread. */
	int start() override;

	/** @brief Stop producer thread. */
	void stop() override;

private:
	static void loop(void *arg);

	Bus &bus_;
	Pool &pool_;
	Thread thr_;
	std::atomic<bool> run_{false};
};

} // namespace zb
