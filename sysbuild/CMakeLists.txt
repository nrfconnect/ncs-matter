#
# Copyright (c) 2026 Nordic Semiconductor
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

#########################################################
# Actions to be performed before the CMake is run       #
#########################################################
function(${SYSBUILD_CURRENT_MODULE_NAME}_pre_cmake)
endfunction(${SYSBUILD_CURRENT_MODULE_NAME}_pre_cmake)

#########################################################
# Actions to be performed before the each Image is built#
#########################################################
function(${SYSBUILD_CURRENT_MODULE_NAME}_pre_image_cmake)

    if(SB_CONFIG_ZEPHYR_CONNECTEDHOMEIP_MODULE AND SB_CONFIG_MATTER_ADD_ON)
    set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP y)
    if(SB_CONFIG_MATTER_ADD_ON_OTA)
        set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP_OTA_REQUESTOR y)
        set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP_OTA_IMAGE_BUILD y)
    else()
        set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP_OTA_REQUESTOR n)
        set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP_OTA_IMAGE_BUILD n)
    endif()
    else()
    set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP n)
    endif()

  if(SB_CONFIG_MATTER_NRF7002EB_INVERSED_PINOUT)
    add_overlay_dts(${DEFAULT_IMAGE} ${ZEPHYR_NCS_MATTER_MODULE_DIR}/dts/nrf54lm20_0_5_1_nrf7002eb.dts)
  endif()

  if(SB_CONFIG_MATTER_NRF7120_WIFI)
    set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP_WIFI y)
    set_config_bool(${DEFAULT_IMAGE} CONFIG_WIFI_NRF71_PATCH y)
    set_config_bool(${DEFAULT_IMAGE} CONFIG_NRF_WIFI_LOW_POWER y)
    set_config_bool(${DEFAULT_IMAGE} CONFIG_MPSL_CX y)
  elseif(SB_CONFIG_MATTER_NRF7120_THREAD)
    set_config_bool(${DEFAULT_IMAGE} CONFIG_CHIP_WIFI n)
    add_overlay_dts(${DEFAULT_IMAGE} "${ZEPHYR_NCS_MATTER_MODULE_DIR}/dts/nrf7120_disable_wifi.overlay")
  endif()

  if(SB_CONFIG_SOC_NRF7120 AND NOT SB_CONFIG_MATTER_NRF7120_THREAD)
    set(nrf7120_wifi_patch_dtsi
      "${ZEPHYR_NRFXLIB_MODULE_DIR}/dts/vendor/nordic/wifi/nrf7120_wifi_patch_0_1_0.dtsi")
    if(SB_CONFIG_BOOTLOADER_MCUBOOT)
      set(nrf7120_wifi_patch_dtsi
        "${ZEPHYR_NRFXLIB_MODULE_DIR}/dts/vendor/nordic/wifi/nrf7120_wifi_patch_0_1_0_mcuboot.dtsi")
    endif()
    add_overlay_dts(${DEFAULT_IMAGE} "${nrf7120_wifi_patch_dtsi}")
  endif()

endfunction(${SYSBUILD_CURRENT_MODULE_NAME}_pre_image_cmake)

#########################################################
# Actions to be performed after the Images are built    #
#########################################################
function(${SYSBUILD_CURRENT_MODULE_NAME}_post_image_cmake)
endfunction(${SYSBUILD_CURRENT_MODULE_NAME}_post_image_cmake)

#########################################################
# Actions to be performed after the CMake is run        #
#########################################################
function(${SYSBUILD_CURRENT_MODULE_NAME}_post_cmake)
  # Matter related configurations
  if(SB_CONFIG_ZEPHYR_CONNECTEDHOMEIP_MODULE AND SB_CONFIG_MATTER_ADD_ON)
    if(SB_CONFIG_MATTER_ADD_ON_FACTORY_DATA_GENERATE)
      include(${ZEPHYR_CONNECTEDHOMEIP_MODULE_DIR}/config/nrfconnect/chip-module/generate_factory_data.cmake)
      nrfconnect_generate_factory_data()
    endif()

    if(SB_CONFIG_MATTER_ADD_ON_OTA AND SB_CONFIG_DFU_MULTI_IMAGE_PACKAGE_BUILD)
      include(${ZEPHYR_CONNECTEDHOMEIP_MODULE_DIR}/config/zephyr/ota-image_sysbuild.cmake)
      chip_ota_image(chip-ota-image
        INPUT_FILES ${CMAKE_BINARY_DIR}/dfu_multi_image.bin
        OUTPUT_FILE ${CMAKE_BINARY_DIR}/${SB_CONFIG_MATTER_ADD_ON_OTA_IMAGE_FILE_NAME}
      )
    endif()
  endif()

endfunction(${SYSBUILD_CURRENT_MODULE_NAME}_post_cmake)

#########################################################
# CMAKE Includes                                        #
#########################################################
include(${CMAKE_CURRENT_LIST_DIR}/matter.cmake)
