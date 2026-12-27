# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_LOG)
	target_sources(app PRIVATE src/Log.cpp)
endif()

if(CONFIG_APP_LOGSTORE)
	target_sources(app PRIVATE
		src/LogStore.cpp
		src/LogBack.cpp
	)
endif()

if(CONFIG_APP_DUMP)
	target_sources(app PRIVATE src/Dump.cpp)
endif()
