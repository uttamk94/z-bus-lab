// SPDX-License-Identifier: Apache-2.0

#pragma once

namespace zb {

/** @brief Module lifecycle interface. */
class ISvc {
public:
	virtual ~ISvc() = default;

	/** @brief Init module. */
	virtual int init() = 0;

	/** @brief Start module. */
	virtual int start() = 0;

	/** @brief Stop module. */
	virtual void stop() = 0;
};

} // namespace zb
