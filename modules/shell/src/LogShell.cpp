// SPDX-License-Identifier: Apache-2.0

#include <stdlib.h>
#include <string.h>

#include <zephyr/shell/shell.h>

#include <log/LogStore.h>
#include <shell/Cmd.h>
#include <shell/Reg.h>

namespace zb {
namespace {

void printEnt(const Ent &ent, const char *text, size_t len, void *arg)
{
	auto *sh = static_cast<const struct shell *>(arg);
	size_t n = len;

	while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r')) {
		n--;
	}
	shell_print(sh, "[%u] %.*s", ent.seq, static_cast<int>(n), text);
}

} // namespace

int cmdLog(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || Reg::logStore == nullptr) {
		shell_print(sh, "usage: zb log <stats|dump|clear> [n]");
		return 0;
	}
	if (strcmp(argv[1], "stats") == 0) {
		LogStore::Stat s{};
		Reg::logStore->stat(s);
		shell_print(sh, "count=%u appends=%u drops=%u lastSeq=%u freeSectors=%d",
			    s.count, s.appends, s.drops, s.lastSeq, s.freeSectors);
		return 0;
	}
	if (strcmp(argv[1], "dump") == 0) {
		int n = argc >= 3 ? atoi(argv[2]) : 20;
		int rc = Reg::logStore->dump(n, printEnt, const_cast<struct shell *>(sh));
		if (rc != 0) {
			shell_error(sh, "dump fail %d", rc);
		}
		return 0;
	}
	if (strcmp(argv[1], "clear") == 0) {
		int rc = Reg::logStore->clear();
		shell_print(sh, rc == 0 ? "clear ok" : "clear fail %d", rc);
		return 0;
	}
	shell_print(sh, "usage: zb log <stats|dump|clear> [n]");
	return 0;
}

} // namespace zb
