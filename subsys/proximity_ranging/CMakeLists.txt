#
# Copyright (c) 2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/ble_rssi_ranging_adapter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/proximity_ranging.cpp
    ${ZEPHYR_CONNECTEDHOMEIP_MODULE_DIR}/src/app/clusters/proximity-ranging-server/BleRssiRangingHelpers.cpp
)
