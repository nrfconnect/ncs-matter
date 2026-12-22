#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

matter_subsys_library(matter-app)

zephyr_library_sources(
  task_executor.cpp
  matter_init.cpp
  matter_event_handler.cpp
)
