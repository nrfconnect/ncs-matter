#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/diagnostic_logs_provider.cpp)

if(CONFIG_MATTER_DIAGNOSTIC_LOGS_CRASH_LOGS)
  # Wrap z_fatal_error to allow injecting crash data into the retention memory.
  target_link_options(app INTERFACE -Wl,--wrap=z_fatal_error)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/diagnostic_logs_crash.cpp)
endif()

if(CONFIG_MATTER_DIAGNOSTIC_LOGS_END_USER_LOGS OR CONFIG_MATTER_DIAGNOSTIC_LOGS_NETWORK_LOGS)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/diagnostic_logs_retention.cpp)
  if(CONFIG_MATTER_DIAGNOSTIC_LOGS_REDIRECT)
    target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/log_backend_diagnostic.cpp)
  endif()
endif()
