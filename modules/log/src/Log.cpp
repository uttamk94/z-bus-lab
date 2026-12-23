// SPDX-License-Identifier: Apache-2.0

#include <log/Log.h>

#include <zephyr/logging/log.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/printk.h>

LOG_MODULE_REGISTER(zlog, LOG_LEVEL_DBG);

namespace zb {

Lv Log::min_ = Lv::I;

void Log::set(Lv lv)
{
	min_ = lv;
}

Lv Log::get()
{
	return min_;
}

void Log::send(Lv lv, const char *tag, const char *fmt, ...)
{
	if (lv < min_) {
		return;
	}
	char buf[192] = {};
	va_list ap;

	va_start(ap, fmt);
	(void)vsnprintk(buf, sizeof(buf), fmt, ap);
	va_end(ap);

	switch (lv) {
	case Lv::V:
	case Lv::D:
		LOG_DBG("[%s] %s", tag, buf);
		break;
	case Lv::I:
		LOG_INF("[%s] %s", tag, buf);
		break;
	case Lv::W:
		LOG_WRN("[%s] %s", tag, buf);
		break;
	default:
		LOG_ERR("[%s] %s", tag, buf);
		break;
	}
	if (lv == Lv::F) {
		log_flush();
	}
}

} // namespace zb
