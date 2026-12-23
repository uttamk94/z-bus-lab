# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_TEMP)
	target_sources(app PRIVATE src/Temp.cpp)
endif()
