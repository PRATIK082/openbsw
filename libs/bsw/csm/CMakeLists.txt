# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_library(csm src/csm/Csm.cpp)

target_include_directories(csm PUBLIC include)

target_link_libraries(csm PUBLIC etl util)

# Optional mbedTLS-backed crypto service. The library is not vendored; point
# MBEDTLS_INCLUDE_DIR / MBEDTLS_CRYPTO_LIBRARY at an installation to enable it.
option(OPENBSW_CSM_USE_MBEDTLS "Build the mbedTLS-backed Csm crypto service" OFF)
if (OPENBSW_CSM_USE_MBEDTLS)
    find_path(MBEDTLS_INCLUDE_DIR mbedtls/aes.h)
    find_library(MBEDTLS_CRYPTO_LIBRARY mbedcrypto)
    if (NOT MBEDTLS_INCLUDE_DIR OR NOT MBEDTLS_CRYPTO_LIBRARY)
        message(FATAL_ERROR "OPENBSW_CSM_USE_MBEDTLS is ON but mbedTLS was not found")
    endif ()

    target_sources(csm PRIVATE src/csm/MbedTlsCryptoService.cpp)
    target_compile_definitions(csm PUBLIC OPENBSW_CSM_USE_MBEDTLS=1)
    target_include_directories(csm PRIVATE ${MBEDTLS_INCLUDE_DIR})
    target_link_libraries(csm PUBLIC ${MBEDTLS_CRYPTO_LIBRARY})
endif ()

if (BUILD_EXECUTABLE STREQUAL "unitTest")
    add_subdirectory(test)
endif ()
