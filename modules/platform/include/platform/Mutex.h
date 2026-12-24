// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <zephyr/kernel.h>

namespace zb {

/** @brief Zephyr mutex wrapper. */
class Mutex {
public:
	/** @brief Create mutex. */
	Mutex();

	Mutex(const Mutex &) = delete;
	Mutex &operator=(const Mutex &) = delete;

	/** @brief Lock mutex. */
	void lock();

	/** @brief Unlock mutex. */
	void unlock();

private:
	k_mutex m_{};
};

/** @brief RAII mutex guard. */
class Lock {
public:
	/** @brief Lock on create. */
	explicit Lock(Mutex &m) : m_(m)
	{
		m_.lock();
	}

	/** @brief Unlock on destroy. */
	~Lock()
	{
		m_.unlock();
	}

	Lock(const Lock &) = delete;
	Lock &operator=(const Lock &) = delete;

private:
	Mutex &m_;
};

} // namespace zb
