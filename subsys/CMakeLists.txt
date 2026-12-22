#
# Copyright (c) 2024 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

set(MATTER_COMMONS_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR})

include(${CMAKE_CURRENT_LIST_DIR}/../cmake/matter_subsys_library.cmake)

zephyr_include_directories(${MATTER_COMMONS_SRC_DIR})

add_subdirectory(app)
add_subdirectory(board)
add_subdirectory(clusters)
add_subdirectory_ifdef(CONFIG_MATTER_BINDING_HANDLER binding)

add_subdirectory_ifdef(CONFIG_MATTER_TEST_EVENT_TRIGGERS event_triggers)
add_subdirectory_ifdef(CONFIG_MATTER_WATCHDOG watchdog)
add_subdirectory_ifdef(CONFIG_MATTER_DIAGNOSTIC_LOGS diagnostic)
add_subdirectory_ifdef(CONFIG_MATTER_TEST_SHELL test)
add_subdirectory_ifdef(CONFIG_MATTER_CERTIFICATION certification)
add_subdirectory_ifdef(CONFIG_PWM pwm)
add_subdirectory_ifdef(CONFIG_MATTER_OPERATIONAL_KEYS_MIGRATION_TO_ITS migration)

if(CONFIG_CHIP_OTA_REQUESTOR OR CONFIG_CHIP_DFU_OVER_BT_SMP)
  add_subdirectory(dfu)
endif()

if(CONFIG_MATTER_PERSISTENT_STORAGE OR CONFIG_MATTER_SETTINGS_SHELL)
  add_subdirectory(persistent_storage)
endif()
