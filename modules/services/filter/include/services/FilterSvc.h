// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/ISensor.h>
#include <interfaces/ISvc.h>

namespace zb {

/** @brief Filter service stub. */
class FilterSvc final : public ISvc {
public:
	/** @brief Bind input sensor. */
	explicit FilterSvc(ISensor &in) : in_(in)
	{
	}

	/** @brief Init service. */
	int init() override;

	/** @brief Start service. */
	int start() override;

	/** @brief Stop service. */
	void stop() override;

private:
	ISensor &in_;
};

} // namespace zb
