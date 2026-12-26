// SPDX-License-Identifier: Apache-2.0

#include <errno.h>
#include <string.h>

#include <zephyr/shell/shell.h>

#include <interfaces/ISensor.h>
#include <interfaces/Sample.h>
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

int cmd160(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "read") != 0) {
		shell_print(sh, "usage: bmi160 read");
		return 0;
	}
	return readImu(sh, Reg::s160);
}

int cmd280(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "read") != 0) {
		shell_print(sh, "usage: bmi280 read");
		return 0;
	}
	return readImu(sh, Reg::s280);
}

int cmdMax(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || strcmp(argv[1], "read") != 0) {
		shell_print(sh, "usage: max30105 read");
		return 0;
	}
	Sample out{};
	int rc = Reg::smax != nullptr ? Reg::smax->read(out) : -ENODEV;

	if (rc != 0) {
		shell_error(sh, "read fail %d", rc);
		return 0;
	}
	shell_print(sh, "ir %.0f red %.0f grn %.0f", static_cast<double>(out.v[0]),
		    static_cast<double>(out.v[1]), static_cast<double>(out.v[2]));
	return 0;
}

} // namespace

#ifdef CONFIG_SHELL
SHELL_CMD_REGISTER(bmi160, NULL, "bmi160 sensor", cmd160);
SHELL_CMD_REGISTER(bmi280, NULL, "bmi280 sensor", cmd280);
SHELL_CMD_REGISTER(max30105, NULL, "max30105 sensor", cmdMax);
#endif

} // namespace zb
