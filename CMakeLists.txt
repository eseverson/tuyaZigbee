set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/cmake/Toolchain.cmake")

CMAKE_MINIMUM_REQUIRED(VERSION 3.22)
PROJECT(tuyaZigbee LANGUAGES C ASM)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Keep OTA A/B versioning out of common/version.h. A decimal cache override is
# deliberately normalized before it reaches the C preprocessor, so `013` can
# never become an accidental octal C literal.
set(MOES_APP_BUILD_OVERRIDE "" CACHE STRING
    "Override application build number for a clean OTA artifact (decimal 0..255; default is Build 12)")
set(MOES_APP_BUILD_EFFECTIVE 12)
if(NOT "${MOES_APP_BUILD_OVERRIDE}" STREQUAL "")
    if(NOT "${MOES_APP_BUILD_OVERRIDE}" MATCHES "^[0-9]+$")
        message(FATAL_ERROR "MOES_APP_BUILD_OVERRIDE must be a decimal integer from 0 to 255")
    endif()
    string(REGEX REPLACE "^0+" "" MOES_APP_BUILD_NORMALIZED "${MOES_APP_BUILD_OVERRIDE}")
    if("${MOES_APP_BUILD_NORMALIZED}" STREQUAL "")
        set(MOES_APP_BUILD_NORMALIZED 0)
    endif()
    if(MOES_APP_BUILD_NORMALIZED GREATER 255)
        message(FATAL_ERROR "MOES_APP_BUILD_OVERRIDE must be in the range 0..255")
    endif()
    set(MOES_APP_BUILD_EFFECTIVE "${MOES_APP_BUILD_NORMALIZED}")
    add_compile_definitions(MOES_APP_BUILD_OVERRIDE=${MOES_APP_BUILD_EFFECTIVE})
endif()
message(STATUS "MOES application build number: ${MOES_APP_BUILD_EFFECTIVE}")

# Test images: a nonzero MOES_APP_TEST_OVERRIDE raises the third byte of the OTA
# file version (normally 0x30) by that much, so test k of build N reports
# 0x11 N (0x30+k) 03. That is above release N, so a unit on N takes it, and
# below release N+1, so the next release still upgrades it. Releases keep
# consecutive build numbers no matter how many test images went out between.
set(MOES_APP_TEST_OVERRIDE "" CACHE STRING
    "Test image number on top of the build number (decimal 0..207; 0 or empty = release)")
set(MOES_APP_TEST_EFFECTIVE 0)
if(NOT "${MOES_APP_TEST_OVERRIDE}" STREQUAL "")
    if(NOT "${MOES_APP_TEST_OVERRIDE}" MATCHES "^[0-9]+$")
        message(FATAL_ERROR "MOES_APP_TEST_OVERRIDE must be a decimal integer from 0 to 207")
    endif()
    string(REGEX REPLACE "^0+" "" MOES_APP_TEST_NORMALIZED "${MOES_APP_TEST_OVERRIDE}")
    if("${MOES_APP_TEST_NORMALIZED}" STREQUAL "")
        set(MOES_APP_TEST_NORMALIZED 0)
    endif()
    if(MOES_APP_TEST_NORMALIZED GREATER 207)
        message(FATAL_ERROR "MOES_APP_TEST_OVERRIDE must be in the range 0..207")
    endif()
    set(MOES_APP_TEST_EFFECTIVE "${MOES_APP_TEST_NORMALIZED}")
endif()
add_compile_definitions(MOES_APP_TEST=${MOES_APP_TEST_EFFECTIVE})
message(STATUS "MOES test image number: ${MOES_APP_TEST_EFFECTIVE} (0 = release)")

ADD_SUBDIRECTORY(cmake_timestamp timestamp)
ADD_SUBDIRECTORY(bootloader)
ADD_SUBDIRECTORY(IASsensor)
ADD_SUBDIRECTORY(switch)
ADD_SUBDIRECTORY(light)
