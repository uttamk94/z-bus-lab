// SPDX-License-Identifier: Apache-2.0

#include <log/LogStore.h>

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>

#include <log/Log.h>

namespace zb {
namespace {

struct Ctx {
	LogStore::Cb cb;
	void *arg;
	const struct flash_area *fap;
	uint32_t start = 0;
	uint32_t remain = UINT32_MAX;
};

int readEnt(const struct fcb_entry_ctx *locCtx, Ctx *ctx)
{
	uint8_t buf[512] = {};
	size_t len = locCtx->loc.fe_data_len;

	if (len > sizeof(buf)) {
		len = sizeof(buf);
	}
	int rc = flash_area_read(locCtx->fap, FCB_ENTRY_FA_DATA_OFF(locCtx->loc), buf, len);
	if (rc != 0) {
		return rc;
	}
	Ent ent{};
	memcpy(&ent, buf, sizeof(ent));
	if (ent.seq < ctx->start) {
		return 0;
	}
	if (ctx->remain > 0) {
		ctx->remain--;
	}
	ctx->cb(ent, reinterpret_cast<const char *>(buf + sizeof(Ent)),
		len - sizeof(Ent), ctx->arg);
	return ctx->remain == 0 ? 1 : 0;
}

int walkCb(struct fcb_entry_ctx *locCtx, void *arg)
{
	return readEnt(locCtx, static_cast<Ctx *>(arg));
}

int countCb(struct fcb_entry_ctx *, void *arg)
{
	auto *count = static_cast<uint32_t *>(arg);

	(*count)++;
	return 0;
}

} // namespace

LogStore::LogStore(Pool &pool) : pool_(pool)
{
}

int LogStore::init()
{
	int rc = flash_area_open(FIXED_PARTITION_ID(log_partition), &fa_);
	if (rc != 0) {
		Log::e("logstore", "area open fail %d", rc);
		return rc;
	}
	uint32_t cnt = ARRAY_SIZE(sects_);
	rc = flash_area_get_sectors(FIXED_PARTITION_ID(log_partition), &cnt, sects_);
	if (rc != 0 && rc != -ENOMEM) {
		Log::e("logstore", "sectors fail %d", rc);
		return rc;
	}
	fcb_.f_magic = 0x5A5A5A5A;
	fcb_.f_version = 1;
	fcb_.f_sectors = sects_;
	fcb_.f_sector_cnt = static_cast<uint16_t>(cnt);
	fcb_.f_scratch_cnt = 1;
	rc = fcb_init(FIXED_PARTITION_ID(log_partition), &fcb_);
	if (rc != 0) {
		Log::e("logstore", "fcb init fail %d", rc);
		return rc;
	}
	struct fcb_entry last {};
	if (fcb_offset_last_n(&fcb_, 1, &last) == 0) {
		Ent ent{};
		uint8_t hdr[sizeof(Ent)] = {};
		if (flash_area_read(fcb_.fap, FCB_ENTRY_FA_DATA_OFF(last), hdr,
				    sizeof(hdr)) == 0) {
			memcpy(&ent, hdr, sizeof(ent));
			seqNext_ = ent.seq + 1;
		}
	}
	logBackAttach(this);
	ready_ = true;
	return 0;
}

int LogStore::start()
{
	run_.store(true);
	return thr_.start(loop, this, 4096, 6, "logwr");
}

void LogStore::stop()
{
	run_.store(false);
	thr_.join();
}

bool LogStore::push(const char *text, size_t len, uint8_t lvl)
{
	if (!ready_ || text == nullptr) {
		drops_.fetch_add(1);
		return false;
	}
	Frame f = pool_.alloc();
	if (!f.ok() || len + 1 > 4096) {
		drops_.fetch_add(1);
		if (f.ok()) {
			f.dec();
		}
		return false;
	}
	f.u8()[0] = lvl;
	memcpy(f.u8() + 1, text, len);
	f.len = static_cast<uint16_t>(len + 1);
	f.inc();
	if (!q_.put(f)) {
		f.dec();
		drops_.fetch_add(1);
		f.dec();
		return false;
	}
	f.dec();
	return true;
}

int LogStore::appendSync(const char *text, size_t len, uint8_t lvl)
{
	return appendEnt(text, len, lvl);
}

void LogStore::addDrop(uint32_t n)
{
	drops_.fetch_add(n);
}

int LogStore::appendEnt(const char *text, size_t len, uint8_t lvl)
{
	uint8_t buf[512] = {};
	size_t total = sizeof(Ent) + len;

	if (total > sizeof(buf)) {
		return -EINVAL;
	}
	Ent ent{};
	{
		Lock lk(seqM_);
		ent.seq = seqNext_++;
	}
	ent.ts = static_cast<uint32_t>(k_uptime_get());
	ent.lvl = lvl;
	memcpy(buf, &ent, sizeof(ent));
	memcpy(buf + sizeof(ent), text, len);

	struct fcb_entry loc {};
	int rc = 0;
	int tries = 0;

	while (tries < static_cast<int>(fcb_.f_sector_cnt)) {
		rc = fcb_append(&fcb_, static_cast<uint16_t>(total), &loc);
		if (rc != -ENOSPC) {
			break;
		}
		rc = fcb_rotate(&fcb_);
		if (rc != 0) {
			break;
		}
		tries++;
	}
	if (rc != 0) {
		drops_.fetch_add(1);
		return rc;
	}
	rc = flash_area_write(fa_, FCB_ENTRY_FA_DATA_OFF(loc), buf, total);
	if (rc == 0) {
		rc = fcb_append_finish(&fcb_, &loc);
	}
	if (rc == 0) {
		appends_.fetch_add(1);
	} else {
		drops_.fetch_add(1);
	}
	return rc;
}

void LogStore::loop(void *arg)
{
	auto *self = static_cast<LogStore *>(arg);

	while (self->run_.load()) {
		Frame f;

		if (!self->q_.get(f, 100)) {
			continue;
		}
		uint8_t lvl = f.len > 0 ? f.u8()[0] : 0;
		const char *text = reinterpret_cast<const char *>(f.u8() + 1);
		size_t len = f.len > 0 ? f.len - 1 : 0;

		(void)self->appendEnt(text, len, lvl);
		f.dec();
	}
}

void LogStore::stat(Stat &out)
{
	uint32_t count = 0;

	(void)fcb_walk(&fcb_, nullptr, countCb, &count);
	out.count = count;
	out.appends = appends_.load();
	out.drops = drops_.load();
	{
		Lock lk(seqM_);
		out.lastSeq = seqNext_ > 0 ? seqNext_ - 1 : 0;
	}
	out.freeSectors = fcb_free_sector_cnt(&fcb_);
}

int LogStore::dump(int n, Cb cb, void *arg)
{
	Ctx ctx{cb, arg, fa_};

	if (n <= 0) {
		return fcb_walk(&fcb_, nullptr, walkCb, &ctx);
	}
	struct fcb_entry loc {};
	uint8_t want = static_cast<uint8_t>(n > 255 ? 255 : n);
	int rc = fcb_offset_last_n(&fcb_, want, &loc);

	if (rc == -ENOENT) {
		return 0;
	}
	if (rc != 0) {
		return rc;
	}
	while (true) {
		struct fcb_entry_ctx locCtx{loc, fa_};
		rc = readEnt(&locCtx, &ctx);
		if (rc != 0) {
			return rc;
		}
		rc = fcb_getnext(&fcb_, &loc);
		if (rc != 0) {
			break;
		}
	}
	return 0;
}

int LogStore::readFrom(uint32_t seq, uint32_t maxCnt, Cb cb, void *arg)
{
	if (fa_ == nullptr) {
		return -ENODEV;
	}
	Ctx ctx{cb, arg, fa_};
	ctx.start = seq;
	ctx.remain = maxCnt == 0 ? UINT32_MAX : maxCnt;
	int rc = fcb_walk(&fcb_, nullptr, walkCb, &ctx);

	return ctx.remain == 0 ? 0 : rc;
}

int LogStore::clear()
{
	Lock lk(seqM_);
	int rc = fcb_clear(&fcb_);

	if (rc == 0) {
		seqNext_ = 1;
	}
	return rc;
}

} // namespace zb
