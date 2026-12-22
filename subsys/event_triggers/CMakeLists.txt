#
# Copyright (c) 2024 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

matter_subsys_library(matter-event-triggers)

zephyr_library_sources(event_triggers.cpp)

zephyr_library_sources_ifdef(CONFIG_MATTER_TEST_EVENT_TRIGGERS_REGISTER_DEFAULTS
  default_event_triggers.cpp)
