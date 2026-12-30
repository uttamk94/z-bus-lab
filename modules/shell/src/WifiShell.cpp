// SPDX-License-Identifier: Apache-2.0

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <interfaces/IWifi.h>
#include <shell/Cmd.h>
#include <shell/Reg.h>

namespace zb {
namespace {

const char *stateName(WifiState s)
{
	switch (s) {
	case WifiState::Off:
		return "off";
	case WifiState::Idle:
		return "idle";
	case WifiState::Connecting:
		return "connecting";
	case WifiState::Connected:
		return "connected";
	case WifiState::Failed:
		return "failed";
	}
	return "?";
}

void printStatus(const struct shell *sh, IWifi *wifi)
{
	char ipb[16] = {};
	char body[512] = {};
	uint16_t rlen = 0;

	wifi->ip(ipb, sizeof(ipb));
	(void)wifi->resp(body, sizeof(body) - 1, &rlen);
	shell_print(sh, "state=%s ip=%s err=%d http=%u len=%u", stateName(wifi->state()), ipb,
		    wifi->lastErr(), wifi->httpCode(), rlen);
	if (rlen > 0) {
		body[rlen < sizeof(body) ? rlen : sizeof(body) - 1] = '\0';
		shell_print(sh, "%s", body);
	}
}

} // namespace

int WifiCmd::run(const struct shell *sh, size_t argc, char **argv)
{
	if (argc < 2 || Reg::wifi == nullptr) {
		shell_print(sh, "usage: zb wifi <connect|status|fetch|disconnect|forget> [ssid pass|url]");
		return 0;
	}
	IWifi *wifi = Reg::wifi;

	if (strcmp(argv[1], "status") == 0) {
		printStatus(sh, wifi);
	} else if (strcmp(argv[1], "connect") == 0 && argc >= 4) {
		int rc = wifi->connect(argv[2], argv[3]);

		shell_print(sh, rc == 0 ? "connecting..." : "connect fail %d", rc);
	} else if (strcmp(argv[1], "fetch") == 0 && argc >= 3) {
		uint32_t seq0 = wifi->fetchSeq();
		int rc = wifi->fetch(argv[2]);

		if (rc != 0) {
			shell_error(sh, "fetch fail %d", rc);
			return 0;
		}
		for (int i = 0; i < 300 && wifi->fetchSeq() == seq0; i++) {
			k_msleep(200);
		}
		printStatus(sh, wifi);
	} else if (strcmp(argv[1], "disconnect") == 0) {
		shell_print(sh, wifi->disconnect() == 0 ? "disconnecting" : "disconnect fail");
	} else if (strcmp(argv[1], "forget") == 0) {
		shell_print(sh, wifi->forget() == 0 ? "creds erased" : "forget fail");
	} else {
		shell_print(sh, "usage: zb wifi <connect|status|fetch|disconnect|forget> [ssid pass|url]");
	}
	return 0;
}

} // namespace zb
