// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <interfaces/ILink.h>
#include <interfaces/ISvc.h>

namespace zb {

/** @brief Wi-Fi link stub. */
class WifiLink final : public ISvc, public ILink {
public:
	/** @brief Init link. */
	int init() override;

	/** @brief Start link. */
	int start() override;

	/** @brief Stop link. */
	void stop() override;

	/** @brief True if link is up. */
	bool up() override;

	/** @brief Send bytes. */
	int send(const uint8_t *data, uint16_t len) override;
};

} // namespace zb
