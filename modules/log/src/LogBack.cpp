// SPDX-License-Identifier: Apache-2.0

#include <string.h>

#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_backend_std.h>
#include <zephyr/logging/log_core.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/logging/log_msg.h>
#include <zephyr/logging/log_output.h>

#include <log/LogStore.h>

namespace zb {
namespace {

struct Ctx {
	char buf[256] = {};
	size_t len = 0;
};

Ctx ctx_;
LogStore *store_ = nullptr;
LiveCb liveCb_ = nullptr;
void *liveArg_ = nullptr;
bool panic_ = false;

int outFn(uint8_t *buf, size_t size, void *)
{
	size_t room = sizeof(ctx_.buf) - 1 - ctx_.len;
	size_t n = size < room ? size : room;

	memcpy(ctx_.buf + ctx_.len, buf, n);
	ctx_.len += n;
	ctx_.buf[ctx_.len] = '\0';
	return static_cast<int>(n);
}

uint8_t outBuf[128] = {};
LOG_OUTPUT_DEFINE(backendOut, outFn, outBuf, sizeof(outBuf));

void process(const struct log_backend *const, union log_msg_generic *msg)
{
	if (store_ == nullptr) {
		return;
	}
	ctx_.len = 0;
	ctx_.buf[0] = '\0';
	log_format_func_t fmt = log_format_func_t_get(LOG_OUTPUT_TEXT);
	uint32_t flags = log_backend_std_get_flags() & ~LOG_OUTPUT_FLAG_COLORS;

	fmt(&backendOut, &msg->log, flags);
	if (ctx_.len == 0) {
		return;
	}
	uint8_t lvl = static_cast<uint8_t>(log_msg_get_level(&msg->log));

	if (liveCb_ != nullptr) {
		liveCb_(ctx_.buf, ctx_.len, lvl, liveArg_);
	}
	if (panic_) {
		(void)store_->appendSync(ctx_.buf, ctx_.len, lvl);
	} else {
		(void)store_->push(ctx_.buf, ctx_.len, lvl);
	}
}

void dropped(const struct log_backend *const, uint32_t cnt)
{
	if (store_ != nullptr) {
		store_->addDrop(cnt);
	}
}

void panicFn(const struct log_backend *const)
{
	panic_ = true;
}

void initFn(const struct log_backend *const backend)
{
	for (uint16_t s = 0; s < log_src_cnt_get(Z_LOG_LOCAL_DOMAIN_ID); s++) {
		(void)log_filter_set(backend, Z_LOG_LOCAL_DOMAIN_ID,
				     static_cast<int16_t>(s), LOG_LEVEL_DBG);
	}
}

const struct log_backend_api api = {
	.process = process,
	.dropped = dropped,
	.panic = panicFn,
	.init = initFn,
};

} // namespace

void logBackAttach(LogStore *s)
{
	store_ = s;
}

void logLiveAttach(LiveCb cb, void *arg)
{
	liveCb_ = cb;
	liveArg_ = arg;
}

} // namespace zb

LOG_BACKEND_DEFINE(logback, zb::api, true);
