// SPDX-License-Identifier: Apache-2.0

#include <stdio.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/shell/shell.h>

#include <shell/Cmd.h>
#include <shell/Reg.h>
#include <storage/Fs.h>

namespace zb {
namespace {

void joinPath(char *out, size_t outLen, const char *name)
{
	if (name[0] == '/') {
		strncpy(out, name, outLen - 1);
		out[outLen - 1] = '\0';
		return;
	}
	snprintf(out, outLen, "/lfs/%s", name);
}

int cmdLs(const struct shell *sh)
{
	struct fs_dir_t dir {};
	int rc = fs_opendir(&dir, "/lfs");
	if (rc != 0) {
		shell_error(sh, "ls fail %d", rc);
		return 0;
	}
	struct fs_dirent ent {};
	while (fs_readdir(&dir, &ent) == 0 && ent.name[0] != '\0') {
		shell_print(sh, "%s %u", ent.name, static_cast<unsigned int>(ent.size));
	}
	fs_closedir(&dir);
	return 0;
}

} // namespace

int cmdFs(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || Reg::fs == nullptr) {
		shell_print(sh, "usage: zb fs <write|read|rm|ls|info> [name] [val]");
		return 0;
	}
	if (strcmp(argv[1], "info") == 0) {
		uint32_t total = 0;
		uint32_t free = 0;
		int rc = Reg::fs->info(&total, &free);
		shell_print(sh, rc == 0 ? "total=%u free=%u" : "info fail %d",
			    rc == 0 ? total : 0, rc == 0 ? free : rc);
		return 0;
	}
	if (strcmp(argv[1], "ls") == 0) {
		return cmdLs(sh);
	}
	if (argc < 3) {
		shell_print(sh, "usage: zb fs <write|read|rm> <name> [val]");
		return 0;
	}
	char path[64] = {};
	joinPath(path, sizeof(path), argv[2]);
	if (strcmp(argv[1], "write") == 0 && argc >= 4) {
		int rc = Reg::fs->write(path, argv[3],
				       static_cast<uint16_t>(strlen(argv[3])));
		shell_print(sh, rc == 0 ? "write ok" : "write fail %d", rc);
	} else if (strcmp(argv[1], "read") == 0) {
		char buf[256] = {};
		uint16_t len = sizeof(buf) - 1;
		int rc = Reg::fs->read(path, buf, &len);
		if (rc == 0) {
			shell_print(sh, "val=%s", buf);
		} else {
			shell_print(sh, "read fail %d", rc);
		}
	} else if (strcmp(argv[1], "rm") == 0) {
		int rc = Reg::fs->rm(path);
		shell_print(sh, rc == 0 ? "rm ok" : "rm fail %d", rc);
	} else {
		shell_print(sh, "usage: zb fs <write|read|rm|ls|info> [name] [val]");
	}
	return 0;
}

} // namespace zb
