// SPDX-License-Identifier: Apache-2.0

#include "App.h"

int main(void)
{
	static zb::App app{};

	int rc = app.init();
	if (rc != 0) {
		return rc;
	}
	return app.start();
}
