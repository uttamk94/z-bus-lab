// SPDX-License-Identifier: Apache-2.0

#include <storage/Cfg.h>

#include <errno.h>

#include <algorithm>

#include <interfaces/Ids.h>
#include <storage/Nvs.h>

namespace zb {
namespace {

int loadOne(Nvs &store, Id id, int &out)
{
	uint32_t v = 0;
	uint16_t len = sizeof(v);
	int rc = store.get(static_cast<uint16_t>(id), &v, &len);

	if (rc != 0) {
		return rc;
	}
	if (len != sizeof(v)) {
		return -EIO;
	}
	out = static_cast<int>(v);
	return 0;
}

int saveOne(Nvs &store, Id id, int v)
{
	uint32_t u = static_cast<uint32_t>(v);

	return store.put(static_cast<uint16_t>(id), &u, sizeof(u));
}

} // namespace

int Cfg::init(Nvs &store)
{
	int v = 0;

	if (loadOne(store, Id::FilterWin, v) == 0) {
		setFilterWin(v);
	}
	if (loadOne(store, Id::LogLvl, v) == 0) {
		setLogLvl(v);
	}
	return 0;
}

int Cfg::save(Nvs &store)
{
	int rc = saveOne(store, Id::FilterWin, win_);

	if (rc != 0) {
		return rc;
	}
	return saveOne(store, Id::LogLvl, lvl_);
}

int Cfg::filterWin() const
{
	return win_;
}

int Cfg::logLvl() const
{
	return lvl_;
}

void Cfg::setFilterWin(int v)
{
	win_ = std::clamp(v, 1, 16);
}

void Cfg::setLogLvl(int v)
{
	lvl_ = std::clamp(v, 0, 6);
}

} // namespace zb
