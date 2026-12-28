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

SensorCmd SensorCmd::inst_;

int SensorCmd::run(const struct shell *sh, size_t argc, char **argv)
{
	return inst_.exec(sh, argc, argv);
}

int SensorCmd::exec(const struct shell *sh, size_t argc, char **argv)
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

int SensorCmd::readImu(const struct shell *sh, ISensor *s)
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

int SensorCmd::readMax(const struct shell *sh, ISensor *s)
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

int SensorCmd::readDist(const struct shell *sh, ISensor *s)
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

void SensorCmd::loop()
{
	while (on_) {
		Sample out{};
		if (Reg::s04 != nullptr && Reg::s04->read(out) == 0) {
			shell_print(sh_, "dist %.3f m", static_cast<double>(out.v[0]));
		}
		for (int i = 0; i < 50 && on_; i++) {
			k_msleep(100);
		}
	}
}

void SensorCmd::loopFn(void *arg)
{
	static_cast<SensorCmd *>(arg)->loop();
}

int SensorCmd::watch(const struct shell *sh)
{
	if (on_) {
		shell_print(sh, "hc04 watch already running");
		return 0;
	}
	if (Reg::s04 == nullptr) {
		shell_error(sh, "hc04 not registered");
		return 0;
	}
	sh_ = sh;
	on_ = true;
	int rc = thr_.start(loopFn, this, 2048, 7, "hcwatch");
	if (rc != 0) {
		on_ = false;
		shell_error(sh, "watch start fail %d", rc);
		return 0;
	}
	shell_print(sh, "hc04 watching every 5s (stop: zb sensor hc04 stop; Ctrl+C does not stop it)");
	return 0;
}

int SensorCmd::watchStop(const struct shell *sh)
{
	if (!on_) {
		shell_print(sh, "hc04 watch not running");
		return 0;
	}
	on_ = false;
	thr_.join();
	shell_print(sh, "hc04 watch stopped");
	return 0;
}

} // namespace zb
