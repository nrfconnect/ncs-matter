#
# Copyright (c) 2024-2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

if(CONFIG_CHIP_OTA_REQUESTOR)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ota/ota_util.cpp)
endif()

if(CONFIG_CHIP_DFU_OVER_BT_SMP)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/smp/dfu_over_smp.cpp)
  target_link_libraries(app PRIVATE MCUBOOT_BOOTUTIL)
endif()
