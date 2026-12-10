# Download and extract Telink Zigbee SDK V3.6.8.7. Telink's wiki URL
# (wiki.telink-semi.cn/.../Zigbee_SDK.zip) is unversioned and now serves a
# newer SDK, so take the pinned GitHub tag instead: its tl_zigbee_sdk/ is
# file-for-file identical to the wiki zip (sha256 0d0859e2...) that
# sdk_patches/ was made against. A build dir that already holds that zip
# keeps using it.
set(DOWNLOAD_URL_SDK "https://github.com/telink-semi/telink_zigbee_sdk/archive/refs/tags/V3.6.8.7.tar.gz")
set(SDK_EXPECTED_SHA256 "8df64bf513e4bd968a1397011f93404ed4e4df4e5d8b313662d621d905486193")
set(DOWNLOAD_PATH_SDK "${CMAKE_CURRENT_BINARY_DIR}/telink_zigbee_sdk-3.6.8.7.tar.gz")
set(LEGACY_SDK_ZIP "${CMAKE_CURRENT_BINARY_DIR}/Zigbee_SDK.zip")
set(LEGACY_SDK_SHA256 "0d0859e2412e3a52e9c3ba012bbf5d5b7c30554b8a96632659bd500ea18f7aa3")
set(SDK_PREFIX_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/tl_zigbee_sdk")
set(SDK_PATCH_TOOL "${CMAKE_CURRENT_LIST_DIR}/../tools/apply_sdk_patches.py")

if(NOT EXISTS ${SDK_PREFIX_LOCATION})
  set(SDK_FROM_LEGACY_ZIP OFF)
  if(EXISTS ${LEGACY_SDK_ZIP})
    file(SHA256 "${LEGACY_SDK_ZIP}" LEGACY_ZIP_SHA256)
    if(LEGACY_ZIP_SHA256 STREQUAL LEGACY_SDK_SHA256)
      set(SDK_FROM_LEGACY_ZIP ON)
    endif()
  endif()

  if(SDK_FROM_LEGACY_ZIP)
    message(STATUS "Extracting SDK from ${LEGACY_SDK_ZIP}")
    execute_process(COMMAND ${CMAKE_COMMAND} -E tar xzf ${LEGACY_SDK_ZIP} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
  else()
    if(NOT EXISTS ${DOWNLOAD_PATH_SDK})
      message(STATUS "Downloading SDK from ${DOWNLOAD_URL_SDK} to ${DOWNLOAD_PATH_SDK}")
      file(DOWNLOAD ${DOWNLOAD_URL_SDK} ${DOWNLOAD_PATH_SDK} SHOW_PROGRESS
        EXPECTED_HASH SHA256=${SDK_EXPECTED_SHA256})
    endif()
    file(SHA256 "${DOWNLOAD_PATH_SDK}" SDK_ARCHIVE_SHA256)
    if(NOT SDK_ARCHIVE_SHA256 STREQUAL SDK_EXPECTED_SHA256)
      message(FATAL_ERROR
        "Pinned Telink SDK archive hash mismatch: expected ${SDK_EXPECTED_SHA256}, got ${SDK_ARCHIVE_SHA256}. "
        "Delete ${DOWNLOAD_PATH_SDK} and download it again.")
    endif()
    message(STATUS "Extracting SDK to ${SDK_PREFIX_LOCATION}")
    execute_process(COMMAND ${CMAKE_COMMAND} -E tar xzf ${DOWNLOAD_PATH_SDK} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    file(RENAME "${CMAKE_CURRENT_BINARY_DIR}/telink_zigbee_sdk-3.6.8.7/tl_zigbee_sdk" "${SDK_PREFIX_LOCATION}")
    file(REMOVE_RECURSE "${CMAKE_CURRENT_BINARY_DIR}/telink_zigbee_sdk-3.6.8.7")
  endif()
endif()

if(NOT EXISTS ${SDK_PREFIX_LOCATION})
  message(FATAL_ERROR "Telink Zigbee SDK not found at ${SDK_PREFIX_LOCATION}")
endif()

find_package(Python3 COMPONENTS Interpreter REQUIRED)
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${SDK_PATCH_TOOL}" --sdk-root "${SDK_PREFIX_LOCATION}"
  RESULT_VARIABLE SDK_PATCH_RESULT
  OUTPUT_VARIABLE SDK_PATCH_OUTPUT
  ERROR_VARIABLE SDK_PATCH_ERROR)
if(NOT SDK_PATCH_RESULT EQUAL 0)
  message(FATAL_ERROR "Telink SDK patching failed:\n${SDK_PATCH_OUTPUT}${SDK_PATCH_ERROR}")
endif()
message(STATUS "${SDK_PATCH_OUTPUT}")

# Download and extract Telink toolchain
set(DOWNLOAD_URL_TOOLCHAIN "http://shyboy.oss-cn-shenzhen.aliyuncs.com/readonly/tc32_gcc_v2.0.tar.bz2")
set(DOWNLOAD_PATH_TOOLCHAIN "${CMAKE_CURRENT_BINARY_DIR}/tc32_gcc_v2.0.tar.bz2")
set(TOOLCHAIN_PREFIX_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/tc32")

if(NOT EXISTS ${TOOLCHAIN_PREFIX_LOCATION})
  if(NOT EXISTS ${DOWNLOAD_PATH_TOOLCHAIN})
    message(STATUS "Downloading SDK from ${DOWNLOAD_URL_TOOLCHAIN} to ${DOWNLOAD_PATH_TOOLCHAIN}")
    file(DOWNLOAD ${DOWNLOAD_URL_TOOLCHAIN} ${DOWNLOAD_PATH_TOOLCHAIN} SHOW_PROGRESS)
  endif()

  message(STATUS "Extracting SDK to ${TOOLCHAIN_PREFIX_LOCATION}")
  execute_process(COMMAND ${CMAKE_COMMAND} -E tar xf ${DOWNLOAD_PATH_TOOLCHAIN} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()
