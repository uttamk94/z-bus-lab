// SPDX-License-Identifier: Apache-2.0

#include <stdlib.h>
#include <string.h>

#include <zephyr/shell/shell.h>

#include <shell/Reg.h>
#include <storage/Nvs.h>

namespace zb {
namespace {

int cmd(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || Reg::nvs == nullptr) {
		shell_print(sh, "usage: nvs <put|get|del|stats> [id] [val]");
		return 0;
	}
	if (strcmp(argv[1], "stats") == 0) {
		shell_print(sh, "free=%d", Reg::nvs->stats());
		return 0;
	}
	if (argc < 3) {
		shell_print(sh, "usage: nvs <put|get|del> <id> [val]");
		return 0;
	}
	uint16_t id = static_cast<uint16_t>(atoi(argv[2]));
	if (strcmp(argv[1], "put") == 0 && argc >= 4) {
		int rc = Reg::nvs->put(id, argv[3], static_cast<uint16_t>(strlen(argv[3])));
		shell_print(sh, rc == 0 ? "put ok" : "put fail %d", rc);
	} else if (strcmp(argv[1], "get") == 0) {
		char buf[256] = {};
		uint16_t len = sizeof(buf) - 1;
		int rc = Reg::nvs->get(id, buf, &len);
		if (rc == 0) {
			shell_print(sh, "val=%s", buf);
		} else {
			shell_print(sh, "get fail %d", rc);
		}
	} else if (strcmp(argv[1], "del") == 0) {
		int rc = Reg::nvs->del(id);
		shell_print(sh, rc == 0 ? "del ok" : "del fail %d", rc);
	} else {
		shell_print(sh, "usage: nvs <put|get|del|stats> [id] [val]");
	}
	return 0;
}

} // namespace

#ifdef CONFIG_SHELL
SHELL_CMD_REGISTER(nvs, NULL, "plain nvs (storage partition)", cmd);
#endif

} // namespace zb
