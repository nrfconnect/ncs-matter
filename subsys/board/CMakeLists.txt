#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

target_sources(app PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/led_widget.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/board.cpp
)

if(CONFIG_MATTER_IO_SHELL)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/io_shell.cpp)
endif()
