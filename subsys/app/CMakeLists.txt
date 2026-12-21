#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

target_sources(app PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/task_executor.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/matter_init.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/matter_event_handler.cpp
)
