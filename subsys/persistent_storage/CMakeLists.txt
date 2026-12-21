#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

if(CONFIG_MATTER_SETTINGS_SHELL)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/persistent_storage_shell.cpp)
endif()

if(CONFIG_MATTER_PERSISTENT_STORAGE)
  target_sources_ifdef(CONFIG_MATTER_SETTINGS_STORAGE_BACKEND app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/backends/persistent_storage_settings.cpp)
  target_sources_ifdef(CONFIG_MATTER_SECURE_STORAGE_BACKEND app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/backends/persistent_storage_secure.cpp)
endif()
