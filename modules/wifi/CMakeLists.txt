# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_WIFI)
	target_sources(app PRIVATE
		src/WifiLink.cpp
		src/Rest.cpp
	)
endif()
