// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>

#include <interfaces/ILink.h>
#include <interfaces/ISvc.h>

#include <ble/DataSvc.h>
#include <ble/LogSvc.h>
#include <ble/WifiSvc.h>
#include <interfaces/IWifi.h>

namespace zb {

class Bus;
class Pool;
class LogStore;

/** @brief BLE peripheral link (GATT, SMP pairing). */
class BleLink final : public ISvc, public ILink {
public:
	/** @brief Bind bus, pool, log store, wifi (nullable). */
	BleLink(Bus *bus, Pool *pool, LogStore *store, IWifi *wifi);

	/** @brief Init link. */
	int init() override;

	/** @brief Start link. */
	int start() override;

	/** @brief Stop link. */
	void stop() override;

	/** @brief True if link is up. */
	bool up() override;

	/** @brief True if advertising. */
	bool advOn() const;

	/** @brief Data notifications sent. */
	uint32_t dataSent() const;

	/** @brief Data frames dropped. */
	uint32_t dataDrop() const;

	/** @brief Live log lines sent. */
	uint32_t liveSent() const;

	/** @brief Live log lines dropped. */
	uint32_t liveDrop() const;

	/** @brief File log lines sent. */
	uint32_t fileSent() const;

	/** @brief Send bytes. */
	int send(const uint8_t *data, uint16_t len) override;

private:
	DataSvc data_;
	LogSvc log_;
	WifiSvc wsvc_;
};

} // namespace zb
