// SPDX-License-Identifier: Apache-2.0

#include <platform/Mutex.h>

namespace zb {

Mutex::Mutex()
{
	k_mutex_init(&m_);
}

void Mutex::lock()
{
	k_mutex_lock(&m_, K_FOREVER);
}

void Mutex::unlock()
{
	k_mutex_unlock(&m_);
}

} // namespace zb
