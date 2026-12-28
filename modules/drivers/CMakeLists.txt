# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

if(CONFIG_APP_BMI160)
	target_sources(app PRIVATE src/Bmi160.cpp)
endif()

if(CONFIG_APP_BMI280)
	target_sources(app PRIVATE src/Bmi280.cpp)
endif()

if(CONFIG_APP_HC04)
	target_sources(app PRIVATE src/Hc04.cpp)
endif()

if(CONFIG_APP_MAX30105)
	target_sources(app PRIVATE src/Max30105.cpp)
endif()
