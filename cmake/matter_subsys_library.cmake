#
# Copyright (c) 2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#
# Helpers for ncs-matter subsys Zephyr libraries (matter-*).
#
# Use matter_subsys_library(name) instead of zephyr_library_named(name) so
# sources see CHIP and application data-model (ZAP) headers. Link `chip` only
# via INTERFACE properties (not zephyr_library_link_libraries(chip)) to avoid
# reordering libCHIP.a after OpenThread archives in the final link.
# `matter-data-model` paths come from the sample's ncs_configure_data_model().

macro(matter_subsys_library name)
  zephyr_library_named(${name})
  matter_subsys_library_configure()
endmacro()

macro(matter_subsys_library_configure)
  zephyr_library_include_directories(
    $<TARGET_PROPERTY:chip,INTERFACE_INCLUDE_DIRECTORIES>
    $<TARGET_PROPERTY:matter-data-model,INCLUDE_DIRECTORIES>
  )
  target_compile_definitions(${ZEPHYR_CURRENT_LIBRARY} PRIVATE
    $<TARGET_PROPERTY:chip,INTERFACE_COMPILE_DEFINITIONS>
    $<TARGET_PROPERTY:matter-data-model,COMPILE_DEFINITIONS>
  )
  add_dependencies(${ZEPHYR_CURRENT_LIBRARY} chip matter-data-model)

  zephyr_library_compile_options($<$<COMPILE_LANGUAGE:CXX>:-std=gnu++17>)
  zephyr_library_compile_options(-Wno-deprecated-declarations)
endmacro()
