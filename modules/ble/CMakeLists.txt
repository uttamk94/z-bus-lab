# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_BLE)
	target_sources(app PRIVATE src/BleLink.cpp src/BleAdv.cpp src/BleConn.cpp
		src/DataSvc.cpp src/LogSvc.cpp src/WifiSvc.cpp)
endif()
