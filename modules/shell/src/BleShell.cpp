// SPDX-License-Identifier: Apache-2.0

#include <string.h>

#include <zephyr/shell/shell.h>

#include <shell/Cmd.h>
#include <shell/Reg.h>

#ifdef CONFIG_APP_BLE
#include <ble/BleConn.h>
#include <ble/BleLink.h>
#endif

namespace zb {

int BleCmd::run(const struct shell *sh, size_t argc, char **argv)
{
#ifdef CONFIG_APP_BLE
	if (argc < 2 || strcmp(argv[1], "stats") != 0 || Reg::ble == nullptr) {
		shell_print(sh, "usage: zb ble stats");
		return 0;
	}
	shell_print(sh, "adv=%d conn=%d peer=%s", Reg::ble->advOn() ? 1 : 0,
		    Reg::ble->up() ? 1 : 0, BleConn::peer());
	shell_print(sh, "data sent=%u drop=%u live sent=%u drop=%u file=%u",
		    Reg::ble->dataSent(), Reg::ble->dataDrop(), Reg::ble->liveSent(),
		    Reg::ble->liveDrop(), Reg::ble->fileSent());
#else
	(void)argc;
	(void)argv;
	shell_print(sh, "ble not enabled");
#endif
	return 0;
}

} // namespace zb
