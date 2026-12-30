// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <atomic>
#include <cstdint>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/net_mgmt.h>

#include <interfaces/ILink.h>
#include <interfaces/ISvc.h>
#include <interfaces/IWifi.h>
#include <platform/MsgQ.h>
#include <platform/Mutex.h>
#include <platform/Thread.h>
#include <wifi/Rest.h>

namespace zb {

class Nvs;

/** @brief Wi-Fi station link with HTTP fetch jobs. */
class WifiLink final : public ISvc, public ILink, public IWifi {
public:
	/** @brief Bind NVS credentials store (nullable). */
	explicit WifiLink(Nvs *nvs);

	/** @brief Load credentials, register events. */
	int init() override;

	/** @brief Start worker thread. */
	int start() override;

	/** @brief Stop worker thread. */
	void stop() override;

	/** @brief True if connected with IPv4. */
	bool up() override;

	/** @brief Send bytes (unsupported). */
	int send(const uint8_t *data, uint16_t len) override;

	/** @brief Connect to AP (async, credentials saved). */
	int connect(const char *ssid, const char *pass) override;

	/** @brief Disconnect from AP. */
	int disconnect() override;

	/** @brief Erase saved credentials. */
	int forget() override;

	/** @brief Queue HTTP GET fetch (async). */
	int fetch(const char *url) override;

	/** @brief Current station state. */
	WifiState state() const override;

	/** @brief Last connect/fetch error. */
	int lastErr() const override;

	/** @brief Last HTTP status code. */
	uint16_t httpCode() const override;

	/** @brief Completed fetch counter. */
	uint32_t fetchSeq() const override;

	/** @brief Copy last response body. */
	int resp(char *buf, uint16_t len, uint16_t *outLen) const override;

	/** @brief Copy current IPv4 address string. */
	void ip(char *buf, uint16_t len) const override;

private:
	struct Job {
		uint8_t op = 0;
		char ssid[33] = {};
		char pass[65] = {};
		char arg[160] = {};
	};

	static constexpr uint8_t OP_CONNECT = 1;
	static constexpr uint8_t OP_DISCONNECT = 2;
	static constexpr uint8_t OP_FETCH = 3;

	/** @brief Worker thread body. */
	static void loop(void *arg);

	/** @brief Network management event handler. */
	static void onMgmt(struct net_mgmt_event_callback *cb, uint64_t event,
			   struct net_if *iface);

	/** @brief Connect with credentials (blocking, up to timeoutMs). */
	int doConnect(const char *ssid, const char *pass, uint32_t timeoutMs);

	/** @brief Disconnect now (blocking request). */
	void doDisconnect();

	/** @brief Try reconnect with backoff. */
	void reconnect();

	/** @brief Save credentials to NVS and members. */
	void saveCreds(const char *ssid, const char *pass);

	/** @brief Load credentials from NVS. */
	void loadCreds();

	/** @brief Queue job for worker. */
	int post(const Job &job);

	/** @brief Sleep in slices while running. */
	void nap(uint32_t ms);

	Nvs *nvs_ = nullptr;
	Rest rest_;
	Thread thr_;
	MsgQ<Job> jobs_{8};
	struct net_mgmt_event_callback mgmtCb_{};
	struct k_sem connSem_{};
	std::atomic<bool> run_{false};
	std::atomic<bool> lost_{false};
	std::atomic<WifiState> state_{WifiState::Off};
	std::atomic<int> err_{0};
	std::atomic<uint16_t> httpCode_{0};
	std::atomic<uint32_t> fetchSeq_{0};
	mutable Mutex m_;
	char ssid_[33] = {};
	char pass_[65] = {};
	char ip_[16] = {};
	char respBuf_[512] = {};
	uint16_t respLen_ = 0;
	bool started_ = false;
	static WifiLink *inst_;
};

} // namespace zb
