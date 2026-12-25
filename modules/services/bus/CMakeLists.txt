# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_BUS)
	target_sources(app PRIVATE src/Bus.cpp)
endif()
