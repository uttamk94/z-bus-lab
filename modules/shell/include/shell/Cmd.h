// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>

#include <zephyr/shell/shell.h>

namespace zb {

/** @brief Sensor subcommand handler. */
int cmdSensor(const struct shell *sh, size_t argc, char **argv);

/** @brief CFG subcommand handler. */
int cmdCfg(const struct shell *sh, size_t argc, char **argv);

/** @brief LOG subcommand handler. */
int cmdLog(const struct shell *sh, size_t argc, char **argv);

/** @brief NVS subcommand handler. */
int cmdNvs(const struct shell *sh, size_t argc, char **argv);

/** @brief FS subcommand handler. */
int cmdFs(const struct shell *sh, size_t argc, char **argv);

/** @brief Bus subcommand handler. */
int cmdBus(const struct shell *sh, size_t argc, char **argv);

/** @brief Poll subcommand handler. */
int cmdPoll(const struct shell *sh, size_t argc, char **argv);

/** @brief Filter subcommand handler. */
int cmdFilter(const struct shell *sh, size_t argc, char **argv);

} // namespace zb
