#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

matter_subsys_library(matter-board)

zephyr_library_sources(
  led_widget.cpp
  board.cpp
)
