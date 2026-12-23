// SPDX-License-Identifier: Apache-2.0

#include <string.h>

#include <log/Log.h>

#include <zephyr/autoconf.h>
#include <zephyr/shell/shell.h>

static int cmdApp(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2) {
		shell_print(sh, "usage: app <ping|ver|log v>");
		return 0;
	}
	if (strcmp(argv[1], "ping") == 0) {
		shell_print(sh, "pong");
	} else if (strcmp(argv[1], "ver") == 0) {
		shell_print(sh, "z-bus-lab %s", CONFIG_BOARD);
	} else if (strcmp(argv[1], "log") == 0 && argc >= 3) {
		zb::Lv lv = zb::Log::get();
		switch (argv[2][0]) {
		case 'v': lv = zb::Lv::V; break;
		case 'd': lv = zb::Lv::D; break;
		case 'i': lv = zb::Lv::I; break;
		case 'w': lv = zb::Lv::W; break;
		case 'e': lv = zb::Lv::E; break;
		case 'c': lv = zb::Lv::C; break;
		case 'f': lv = zb::Lv::F; break;
		default: break;
		}
		zb::Log::set(lv);
		shell_print(sh, "log level set");
		zb::Log::v("shell", "verbose on");
	} else {
		shell_error(sh, "unknown cmd");
	}
	return 0;
}

SHELL_CMD_REGISTER(app, NULL, "app commands", cmdApp);
