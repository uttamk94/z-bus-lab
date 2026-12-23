// SPDX-License-Identifier: Apache-2.0

#include <string.h>

#include <zephyr/autoconf.h>
#include <zephyr/shell/shell.h>

static int cmdApp(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2) {
		shell_print(sh, "usage: app <ping|ver>");
		return 0;
	}
	if (strcmp(argv[1], "ping") == 0) {
		shell_print(sh, "pong");
	} else if (strcmp(argv[1], "ver") == 0) {
		shell_print(sh, "z-bus-lab %s", CONFIG_BOARD);
	} else {
		shell_error(sh, "unknown cmd");
	}
	return 0;
}

SHELL_CMD_REGISTER(app, NULL, "app commands", cmdApp);
