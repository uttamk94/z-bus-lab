# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_SHELL)
	target_sources(app PRIVATE
		src/Reg.cpp
		src/Shell.cpp
		src/SensorShell.cpp
		src/CfgShell.cpp
		src/NvsShell.cpp
		src/FsShell.cpp
		src/LogShell.cpp
		src/PipeShell.cpp
		src/BleShell.cpp
		src/WifiShell.cpp
	)
endif()
