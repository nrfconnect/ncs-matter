#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

matter_subsys_library(matter-persistent-storage)

zephyr_library_sources_ifdef(CONFIG_MATTER_SETTINGS_SHELL persistent_storage_shell.cpp)

if(CONFIG_MATTER_PERSISTENT_STORAGE)
  zephyr_library_sources_ifdef(CONFIG_MATTER_SETTINGS_STORAGE_BACKEND
    backends/persistent_storage_settings.cpp)
  zephyr_library_sources_ifdef(CONFIG_MATTER_SECURE_STORAGE_BACKEND
    backends/persistent_storage_secure.cpp)
endif()
