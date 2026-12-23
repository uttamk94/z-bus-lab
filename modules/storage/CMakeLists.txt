# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_STORAGE)
	target_sources(app PRIVATE
		src/NvDb.cpp
		src/Fs.cpp
	)
endif()
