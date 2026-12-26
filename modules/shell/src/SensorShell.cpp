// SPDX-License-Identifier: Apache-2.0

#include <errno.h>
#include <string.h>

#include <interfaces/ISensor.h>
#include <interfaces/Sample.h>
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

} // namespace

int cmdSensor(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 3 || strcmp(argv[2], "read") != 0) {
		shell_print(sh, "usage: zb sensor <bmi160|bmi280|max30105> read");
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
	shell_print(sh, "usage: zb sensor <bmi160|bmi280|max30105> read");
	return 0;
}

} // namespace zb
