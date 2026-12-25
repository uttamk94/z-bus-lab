// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/Frame.h>

namespace zb {

class Pool;

/** @brief DSP pipeline step. */
class IStep {
public:
	virtual ~IStep() = default;

	/** @brief Transform frame in place, false = no output yet. */
	virtual bool run(Frame &f, Pool &pool) = 0;
};

} // namespace zb
