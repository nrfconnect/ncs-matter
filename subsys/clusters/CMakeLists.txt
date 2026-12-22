#
# Copyright (c) 2024 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

matter_subsys_library(matter-clusters)

zephyr_library_sources(
  cluster_init.cpp
  identify.cpp
)

zephyr_linker_sources(SECTIONS cluster_init.ld)
