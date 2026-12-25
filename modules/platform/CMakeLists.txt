# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_PLATFORM)
	target_sources(app PRIVATE
		src/Thread.cpp
		src/Mutex.cpp
		src/Timer.cpp
		src/I2c.cpp
		src/Pool.cpp
	)
endif()
