#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

matter_subsys_library(matter-diagnostic)

zephyr_library_sources(diagnostic_logs_provider.cpp)

if(CONFIG_MATTER_DIAGNOSTIC_LOGS_CRASH_LOGS)
  # Wrap z_fatal_error to allow injecting crash data into the retention memory.
  target_link_options(matter-diagnostic INTERFACE -Wl,--wrap=z_fatal_error)
  zephyr_library_sources(diagnostic_logs_crash.cpp)
endif()

if(CONFIG_MATTER_DIAGNOSTIC_LOGS_END_USER_LOGS OR CONFIG_MATTER_DIAGNOSTIC_LOGS_NETWORK_LOGS)
  zephyr_library_sources(diagnostic_logs_retention.cpp)
  zephyr_library_sources_ifdef(CONFIG_MATTER_DIAGNOSTIC_LOGS_REDIRECT
    log_backend_diagnostic.cpp)
endif()
