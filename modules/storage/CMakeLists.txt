# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_STORAGE)
	target_sources(app PRIVATE
		src/Cfg.cpp
		src/Nvs.cpp
		src/Fs.cpp
	)
endif()
