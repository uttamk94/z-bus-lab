// SPDX-License-Identifier: Apache-2.0

#include <stdlib.h>
#include <string.h>

#include <zephyr/shell/shell.h>

#include <interfaces/Ids.h>
#include <log/Log.h>
#include <services/FilterSvc.h>
#include <shell/Cmd.h>
#include <shell/Reg.h>
#include <storage/Cfg.h>
#include <storage/Nvs.h>

namespace zb {
namespace {

const char *lvlName(int v)
{
	static const char names[] = "vdiwecf";

	return v >= 0 && v <= 6 ? &names[v] : "?";
}

} // namespace

int cmdCfg(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || Reg::cfg == nullptr || Reg::nvs == nullptr) {
		shell_print(sh, "usage: zb cfg <get|set> [key] [val]");
		return 0;
	}
	if (strcmp(argv[1], "get") == 0) {
		shell_print(sh, "filter/win=%d log/lvl=%c(%d)", Reg::cfg->filterWin(),
			    lvlName(Reg::cfg->logLvl())[0], Reg::cfg->logLvl());
		return 0;
	}
	if (strcmp(argv[1], "set") != 0 || argc < 4) {
		shell_print(sh, "usage: zb cfg set <filter/win|log/lvl> <val>");
		return 0;
	}
	const char *key = argv[2];
	uint32_t u = 0;

	if (strcmp(key, "filter/win") == 0) {
		Reg::cfg->setFilterWin(atoi(argv[3]));
		u = static_cast<uint32_t>(Reg::cfg->filterWin());
	} else if (strcmp(key, "log/lvl") == 0) {
		const char *p = strchr("vdiwecf", argv[3][0]);
		if (p == nullptr) {
			shell_error(sh, "bad level");
			return 0;
		}
		u = static_cast<uint32_t>(p - "vdiwecf");
		Reg::cfg->setLogLvl(static_cast<int>(u));
	} else {
		shell_error(sh, "unknown key");
		return 0;
	}
	Id id = strcmp(key, "filter/win") == 0 ? Id::FilterWin : Id::LogLvl;
	int rc = Reg::nvs->put(static_cast<uint16_t>(id), &u, sizeof(u));
	if (rc != 0) {
		shell_error(sh, "save fail %d", rc);
		return 0;
	}
	if (id == Id::FilterWin) {
		if (Reg::filter != nullptr) {
			Reg::filter->setWin(Reg::cfg->filterWin());
		}
	} else {
		Log::set(static_cast<Lv>(u));
	}
	shell_print(sh, "set ok");
	return 0;
}

} // namespace zb
