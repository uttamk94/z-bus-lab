// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <cstdint>

#include <zephyr/shell/shell.h>

#include <interfaces/ISensor.h>
#include <platform/Thread.h>

namespace zb {

struct Ent;

/** @brief Sensor subcommand handler. */
class SensorCmd final {
public:
	/** @brief Dispatch sensor subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);

private:
	/** @brief Execute sensor subcommand. */
	int exec(const struct shell *sh, size_t argc, char **argv);

	/** @brief Print one IMU sample. */
	int readImu(const struct shell *sh, ISensor *s);

	/** @brief Print one pulse sample. */
	int readMax(const struct shell *sh, ISensor *s);

	/** @brief Print one distance sample. */
	int readDist(const struct shell *sh, ISensor *s);

	/** @brief Start repeating distance watch. */
	int watch(const struct shell *sh);

	/** @brief Stop repeating distance watch. */
	int watchStop(const struct shell *sh);

	/** @brief Watch thread body. */
	void loop();

	/** @brief Watch thread trampoline. */
	static void loopFn(void *arg);

	bool on_ = false;
	const struct shell *sh_ = nullptr;
	Thread thr_{};
	static SensorCmd inst_;
};

/** @brief CFG subcommand handler. */
class CfgCmd final {
public:
	/** @brief Dispatch cfg subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);

private:
	/** @brief Level value to letter. */
	static const char *lvlName(int v);
};

/** @brief Log subcommand handler. */
class LogCmd final {
public:
	/** @brief Dispatch log subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);

private:
	/** @brief Print one stored log entry. */
	static void printEnt(const Ent &ent, const char *text, size_t len, void *arg);
};

/** @brief NVS subcommand handler. */
class NvsCmd final {
public:
	/** @brief Dispatch nvs subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);
};

/** @brief FS subcommand handler. */
class FsCmd final {
public:
	/** @brief Dispatch fs subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);

private:
	/** @brief Build path under /lfs. */
	static void joinPath(char *out, size_t outLen, const char *name);

	/** @brief List /lfs directory. */
	static int ls(const struct shell *sh);
};

/** @brief Bus subcommand handler. */
class BusCmd final {
public:
	/** @brief Dispatch bus subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);
};

/** @brief Poll subcommand handler. */
class PollCmd final {
public:
	/** @brief Dispatch poll subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);

private:
	/** @brief Inject synthetic frames. */
	static bool inject(int cnt);

	static uint32_t seq_;
};

/** @brief BLE subcommand handler. */
class BleCmd final {
public:
	/** @brief Dispatch ble subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);
};

/** @brief Wi-Fi subcommand handler. */
class WifiCmd final {
public:
	/** @brief Dispatch wifi subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);
};

/** @brief Filter subcommand handler. */
class FilterCmd final {
public:
	/** @brief Dispatch filter subcommand. */
	static int run(const struct shell *sh, size_t argc, char **argv);
};

} // namespace zb
