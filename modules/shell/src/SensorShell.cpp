// SPDX-License-Identifier: Apache-2.0

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <interfaces/ISensor.h>
#include <interfaces/Sample.h>
#include <platform/Thread.h>
#include <shell/Cmd.h>
#include <shell/Reg.h>

namespace zb {
namespace {

int readImu(const struct shell *sh, ISensor *s)
{
	Sample out{};
	int rc = s != nullptr ? s->read(out) : -ENODEV;

	if (rc != 0) {
		shell_error(sh, "read fail %d", rc);
		return 0;
	}
	shell_print(sh, "acc %.3f %.3f %.3f gyr %.3f %.3f %.3f temp %.2f",
		    static_cast<double>(out.v[0]), static_cast<double>(out.v[1]),
		    static_cast<double>(out.v[2]), static_cast<double>(out.v[3]),
		    static_cast<double>(out.v[4]), static_cast<double>(out.v[5]),
		    static_cast<double>(out.v[6]));
	return 0;
}

int readMax(const struct shell *sh, ISensor *s)
{
	Sample out{};
	int rc = s != nullptr ? s->read(out) : -ENODEV;

	if (rc != 0) {
		shell_error(sh, "read fail %d", rc);
		return 0;
	}
	shell_print(sh, "ir %.0f red %.0f grn %.0f", static_cast<double>(out.v[0]),
		    static_cast<double>(out.v[1]), static_cast<double>(out.v[2]));
	return 0;
}

int readDist(const struct shell *sh, ISensor *s)
{
	Sample out{};
	int rc = s != nullptr ? s->read(out) : -ENODEV;

	if (rc != 0) {
		shell_error(sh, "read fail %d", rc);
		return 0;
	}
	shell_print(sh, "dist %.3f m", static_cast<double>(out.v[0]));
	return 0;
}

bool watchRun_ = false;
const struct shell *watchSh_ = nullptr;
Thread watchThr_;

void watchLoop(void *)
{
	while (watchRun_) {
		(void)readDist(watchSh_, Reg::s04);
		for (int i = 0; i < 50 && watchRun_; i++) {
			k_msleep(100);
		}
	}
}

int watch(const struct shell *sh)
{
	if (watchRun_) {
		shell_print(sh, "hc04 watch already running");
		return 0;
	}
	if (Reg::s04 == nullptr) {
		shell_error(sh, "hc04 not registered");
		return 0;
	}
	watchSh_ = sh;
	watchRun_ = true;
	int rc = watchThr_.start(watchLoop, nullptr, 2048, 7, "hcwatch");
	if (rc != 0) {
		watchRun_ = false;
		shell_error(sh, "watch start fail %d", rc);
		return 0;
	}
	shell_print(sh, "hc04 watching every 5s (zb sensor hc04 stop)");
	return 0;
}

int watchStop(const struct shell *sh)
{
	if (!watchRun_) {
		shell_print(sh, "hc04 watch not running");
		return 0;
	}
	watchRun_ = false;
	watchThr_.join();
	shell_print(sh, "hc04 watch stopped");
	return 0;
}

} // namespace

int cmdSensor(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 3) {
		shell_print(sh, "usage: zb sensor <bmi160|bmi280|max30105|hc04> <read|watch|stop>");
		return 0;
	}
	if (strcmp(argv[1], "hc04") == 0 && strcmp(argv[2], "watch") == 0) {
		return watch(sh);
	}
	if (strcmp(argv[1], "hc04") == 0 && strcmp(argv[2], "stop") == 0) {
		return watchStop(sh);
	}
	if (strcmp(argv[2], "read") != 0) {
		shell_print(sh, "usage: zb sensor <bmi160|bmi280|max30105|hc04> read");
		return 0;
	}
	if (strcmp(argv[1], "bmi160") == 0) {
		return readImu(sh, Reg::s160);
	}
	if (strcmp(argv[1], "bmi280") == 0) {
		return readImu(sh, Reg::s280);
	}
	if (strcmp(argv[1], "max30105") == 0) {
		return readMax(sh, Reg::smax);
	}
	if (strcmp(argv[1], "hc04") == 0) {
		return readDist(sh, Reg::s04);
	}
	shell_print(sh, "usage: zb sensor <bmi160|bmi280|max30105|hc04> read");
	return 0;
}

} // namespace zb
