#
# Copyright (c) 2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#
# Ensures that the Matter library build uses a gn version supported by the
# Matter SDK, without modifying the nRF Connect SDK toolchain or the Matter SDK.
#
# The Matter SDK looks up gn with find_program(GN_EXECUTABLE gn) when its Zephyr
# module is processed. ncs-matter is processed before the Matter SDK module, so
# setting the GN_EXECUTABLE cache variable here makes the Matter SDK use the gn
# selected below. If the gn found on PATH is older than the version required by
# the Matter SDK and Pigweed, the gn version pinned by Pigweed is downloaded from
# CIPD and kept in the ncs-matter .gn-install directory, which the repository
# ignores.

if(NCS_MATTER_GN_INSTALL_SETUP)
  return()
endif()
set(NCS_MATTER_GN_INSTALL_SETUP TRUE)

# Pigweed's build files use the path_exists() function, which was added in
# gn 2211, also with Matter SDK versions that state an older minimum gn version
# in chip_gn.cmake. Use the newer of the two versions.
set(NCS_MATTER_GN_MIN_VERSION 2211)
set(NCS_MATTER_CHIP_GN_CMAKE "${ZEPHYR_CONNECTEDHOMEIP_MODULE_DIR}/config/common/cmake/chip_gn.cmake")
file(STRINGS "${NCS_MATTER_CHIP_GN_CMAKE}" min_gn_version_line
  REGEX "^set\\(MIN_GN_VERSION [0-9]+\\)" LIMIT_COUNT 1)
if(min_gn_version_line MATCHES "^set\\(MIN_GN_VERSION ([0-9]+)\\)")
  if(CMAKE_MATCH_1 VERSION_GREATER NCS_MATTER_GN_MIN_VERSION)
    set(NCS_MATTER_GN_MIN_VERSION "${CMAKE_MATCH_1}")
  endif()
endif()
set(NCS_MATTER_GN_INSTALL_DIR "${ZEPHYR_NCS_MATTER_MODULE_DIR}/.gn-install")
set(NCS_MATTER_GN_CIPD_URL "https://chrome-infra-packages.appspot.com/dl/gn/gn")

# Sets ${result} to TRUE if the gn at ${gn} is supported. As in the Matter SDK
# version check, the placeholder versions of gn builds without git history (0)
# and of Debian's generate-ninja package (1000) are accepted.
function(ncs_matter_gn_supported gn result)
  set(${result} FALSE PARENT_SCOPE)
  # Not checked with if(EXISTS), which is false for a file that can be run but
  # not read.
  if(NOT gn)
    return()
  endif()

  execute_process(
    COMMAND "${gn}" --version
    OUTPUT_VARIABLE gn_version
    RESULT_VARIABLE gn_result
    ERROR_QUIET
  )
  if(NOT gn_result EQUAL 0 OR NOT gn_version MATCHES "^([0-9]+)")
    return()
  endif()

  set(gn_version "${CMAKE_MATCH_1}")
  if(gn_version EQUAL 0 OR gn_version EQUAL 1000 OR
     NOT gn_version VERSION_LESS NCS_MATTER_GN_MIN_VERSION)
    set(${result} TRUE PARENT_SCOPE)
  endif()
endfunction()

# Sets ${result} to the CIPD tag of the gn version pinned by Pigweed.
function(ncs_matter_gn_pinned_tag result)
  set(pigweed_json
    "${ZEPHYR_CONNECTEDHOMEIP_MODULE_DIR}/third_party/pigweed/repo/pw_env_setup/py/pw_env_setup/cipd_setup/pigweed.json")
  if(NOT EXISTS "${pigweed_json}")
    message(FATAL_ERROR "Cannot find the gn version pinned by Pigweed: ${pigweed_json} does not exist")
  endif()

  file(READ "${pigweed_json}" pigweed_packages)
  string(JSON packages_count LENGTH "${pigweed_packages}" packages)
  math(EXPR last_package "${packages_count} - 1")
  foreach(i RANGE ${last_package})
    string(JSON package_path GET "${pigweed_packages}" packages ${i} path)
    if(package_path MATCHES "^gn/gn/")
      string(JSON tag GET "${pigweed_packages}" packages ${i} tags 0)
      set(${result} "${tag}" PARENT_SCOPE)
      return()
    endif()
  endforeach()

  message(FATAL_ERROR "Cannot find the gn package in ${pigweed_json}")
endfunction()

# Sets ${result} to the CIPD platform name of the host.
function(ncs_matter_gn_cipd_platform result)
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(os linux)
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(os mac)
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(os windows)
  else()
    message(FATAL_ERROR "Cannot install gn: unsupported host system ${CMAKE_HOST_SYSTEM_NAME}")
  endif()

  string(TOLOWER "${CMAKE_HOST_SYSTEM_PROCESSOR}" arch)
  if(arch MATCHES "^(x86_64|amd64)$")
    set(arch amd64)
  elseif(arch MATCHES "^(aarch64|arm64)$")
    set(arch arm64)
  else()
    message(FATAL_ERROR "Cannot install gn: unsupported host processor ${CMAKE_HOST_SYSTEM_PROCESSOR}")
  endif()

  set(${result} "${os}-${arch}" PARENT_SCOPE)
endfunction()

function(ncs_matter_ensure_gn)
  if(CMAKE_HOST_WIN32)
    set(gn_name gn.exe)
  else()
    set(gn_name gn)
  endif()

  # If an earlier configuration selected a gn installed here, look up gn on PATH
  # again, as the Matter SDK or the gn on PATH may have changed since then.
  string(FIND "${GN_EXECUTABLE}" "${NCS_MATTER_GN_INSTALL_DIR}/" installed_gn)
  if(installed_gn EQUAL 0)
    unset(GN_EXECUTABLE CACHE)
  endif()

  # Use the gn found on PATH if it is supported.
  find_program(GN_EXECUTABLE gn)
  ncs_matter_gn_supported("${GN_EXECUTABLE}" gn_supported)
  if(gn_supported)
    return()
  endif()

  ncs_matter_gn_pinned_tag(gn_tag)
  string(REGEX REPLACE "^git_revision:" "" gn_revision "${gn_tag}")
  set(gn_dir "${NCS_MATTER_GN_INSTALL_DIR}/${gn_revision}")
  set(gn "${gn_dir}/${gn_name}")

  file(MAKE_DIRECTORY "${NCS_MATTER_GN_INSTALL_DIR}")
  set(gn_lock_file "${NCS_MATTER_GN_INSTALL_DIR}/.install.lock")
  file(LOCK "${gn_lock_file}" TIMEOUT 600 RESULT_VARIABLE lock_result)
  if(NOT lock_result EQUAL 0)
    message(FATAL_ERROR "Failed to acquire gn install lock (${gn_lock_file}): ${lock_result}")
  endif()

  if(NOT EXISTS "${gn}")
    ncs_matter_gn_cipd_platform(gn_platform)
    set(gn_url "${NCS_MATTER_GN_CIPD_URL}/${gn_platform}/+/${gn_tag}")
    set(gn_zip "${NCS_MATTER_GN_INSTALL_DIR}/gn-${gn_revision}.zip")
    set(gn_tmp_dir "${gn_dir}.tmp")

    if(GN_EXECUTABLE)
      set(found_gn " (found unsupported ${GN_EXECUTABLE})")
    endif()
    message(STATUS "Installing gn ${gn_tag} from CIPD into ${gn_dir}${found_gn}")

    file(DOWNLOAD "${gn_url}" "${gn_zip}" TLS_VERIFY ON STATUS download_status)
    list(GET download_status 0 download_result)
    if(NOT download_result EQUAL 0)
      list(GET download_status 1 download_error)
      file(REMOVE "${gn_zip}")
      file(LOCK "${gn_lock_file}" RELEASE)
      message(FATAL_ERROR
        "Failed to download gn from ${gn_url}: ${download_error}\n"
        "Install gn ${NCS_MATTER_GN_MIN_VERSION} or newer and add it to PATH, or set "
        "GN_EXECUTABLE to its path.")
    endif()

    file(REMOVE_RECURSE "${gn_tmp_dir}")
    file(ARCHIVE_EXTRACT INPUT "${gn_zip}" DESTINATION "${gn_tmp_dir}")
    file(REMOVE "${gn_zip}")
    if(NOT EXISTS "${gn_tmp_dir}/${gn_name}")
      file(REMOVE_RECURSE "${gn_tmp_dir}")
      file(LOCK "${gn_lock_file}" RELEASE)
      message(FATAL_ERROR "The gn package downloaded from ${gn_url} does not contain ${gn_name}")
    endif()
    file(RENAME "${gn_tmp_dir}" "${gn_dir}")
  endif()

  file(LOCK "${gn_lock_file}" RELEASE)

  ncs_matter_gn_supported("${gn}" gn_supported)
  if(NOT gn_supported)
    message(FATAL_ERROR "The gn installed in ${gn_dir} cannot be used")
  endif()

  set(GN_EXECUTABLE "${gn}" CACHE FILEPATH "Path to the gn executable" FORCE)
endfunction()

ncs_matter_ensure_gn()
