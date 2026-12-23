// SPDX-License-Identifier: Apache-2.0

#pragma once

namespace zb {

/** @brief App orchestrator and composition root. */
class App {
public:
	/** @brief Init modules in dependency order. */
	int init();

	/** @brief Start modules and run platform self-test. */
	int start();
};

} // namespace zb
