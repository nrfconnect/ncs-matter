# Copyright (c) 2026 Nordic Semiconductor ASA
# SPDX-License-Identifier: Apache-2.0
#
# This CMake file is picked by the Zephyr build system because it is defined
# as the module CMake entry point (see zephyr/module.yml).

if(CONFIG_CHIP)
	# Use a gn version supported by the Matter SDK. It must be set before the
	# Matter SDK module looks up gn.
	if(CONFIG_MATTER_GN_INSTALL)
		include(${CMAKE_CURRENT_LIST_DIR}/cmake/gn_install.cmake)
	endif()

	# Enable GNU STD support.
	include(${ZEPHYR_CONNECTEDHOMEIP_MODULE_DIR}/config/nrfconnect/app/enable-gnu-std.cmake)

	add_subdirectory(subsys)
endif()
