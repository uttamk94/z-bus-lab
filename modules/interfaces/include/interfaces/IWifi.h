// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

namespace zb {

/** @brief Wi-Fi station state. */
enum class WifiState : uint8_t {
	Off,
	Idle,
	Connecting,
	Connected,
	Failed,
};

/** @brief Wi-Fi station + HTTP fetch interface. */
class IWifi {
public:
	virtual ~IWifi() = default;

	/** @brief Connect to AP (async, credentials saved). */
	virtual int connect(const char *ssid, const char *pass) = 0;

	/** @brief Disconnect from AP. */
	virtual int disconnect() = 0;

	/** @brief Erase saved credentials. */
	virtual int forget() = 0;

	/** @brief Queue HTTP GET fetch (async). */
	virtual int fetch(const char *url) = 0;

	/** @brief Current station state. */
	virtual WifiState state() const = 0;

	/** @brief Last connect/fetch error. */
	virtual int lastErr() const = 0;

	/** @brief Last HTTP status code. */
	virtual uint16_t httpCode() const = 0;

	/** @brief Completed fetch counter. */
	virtual uint32_t fetchSeq() const = 0;

	/** @brief Copy last response body. */
	virtual int resp(char *buf, uint16_t len, uint16_t *outLen) const = 0;

	/** @brief Copy current IPv4 address string. */
	virtual void ip(char *buf, uint16_t len) const = 0;
};

} // namespace zb
