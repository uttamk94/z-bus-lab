// SPDX-License-Identifier: Apache-2.0

#include <string.h>

#include <log/Log.h>
#include <shell/Cmd.h>

#include <zephyr/autoconf.h>
#include <zephyr/shell/shell.h>

class ZbRoot final {
public:
	static int run(const struct shell *sh, size_t argc, char **argv);

private:
	static void usage(const struct shell *sh);
};

void ZbRoot::usage(const struct shell *sh)
{
	shell_print(sh, "usage: zb <ping|ver|log|sensor|cfg|nvs|fs|bus|poll|filter|ble|wifi> ...");
	shell_print(sh, "  zb ping");
	shell_print(sh, "  zb ver");
	shell_print(sh, "  zb log <v|d|i|w|e|c|f>");
	shell_print(sh, "  zb log <stats|dump|clear> [n]");
	shell_print(sh, "  zb sensor <bmi160|bmi280|max30105|hc04> read");
	shell_print(sh, "  zb sensor hc04 <watch|stop>");
	shell_print(sh, "  zb cfg <get|set> [key] [val]");
	shell_print(sh, "  zb nvs <put|get|del|stats> [id] [val]");
	shell_print(sh, "  zb fs <write|read|rm|ls|info> [name] [val]");
	shell_print(sh, "  zb bus stats");
	shell_print(sh, "  zb poll inject");
	shell_print(sh, "  zb filter stats");
	shell_print(sh, "  zb ble stats");
	shell_print(sh, "  zb wifi <connect|status|fetch|disconnect|forget> [ssid pass|url]");
}

int ZbRoot::run(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2) {
		usage(sh);
		return 0;
	}
	if (strcmp(argv[1], "ping") == 0) {
		shell_print(sh, "pong");
	} else if (strcmp(argv[1], "ver") == 0) {
		shell_print(sh, "z-bus-lab %s", CONFIG_BOARD);
	} else if (strcmp(argv[1], "log") == 0 && argc >= 3 &&
		   (strcmp(argv[2], "stats") == 0 || strcmp(argv[2], "dump") == 0 ||
		    strcmp(argv[2], "clear") == 0)) {
		return zb::LogCmd::run(sh, argc - 1, argv + 1);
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
	} else if (strcmp(argv[1], "sensor") == 0) {
		return zb::SensorCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "cfg") == 0) {
		return zb::CfgCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "nvs") == 0) {
		return zb::NvsCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "fs") == 0) {
		return zb::FsCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "bus") == 0) {
		return zb::BusCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "poll") == 0) {
		return zb::PollCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "filter") == 0) {
		return zb::FilterCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "ble") == 0) {
		return zb::BleCmd::run(sh, argc - 1, argv + 1);
	} else if (strcmp(argv[1], "wifi") == 0) {
		return zb::WifiCmd::run(sh, argc - 1, argv + 1);
	} else {
		usage(sh);
	}
	return 0;
}

SHELL_CMD_REGISTER(zb, NULL, "z-bus-lab commands", ZbRoot::run);
