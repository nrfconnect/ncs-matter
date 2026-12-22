#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

matter_subsys_library(matter-dfu)

zephyr_library_sources_ifdef(CONFIG_CHIP_OTA_REQUESTOR ota/ota_util.cpp)

if(CONFIG_CHIP_DFU_OVER_BT_SMP)
  zephyr_library_sources(smp/dfu_over_smp.cpp)
  zephyr_library_link_libraries(MCUBOOT_BOOTUTIL)
endif()
