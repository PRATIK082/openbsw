# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_library(
    flashtransfer
    src/flashtransfer/FlashTransferSession.cpp
    src/flashtransfer/BankedFlashManager.cpp
    src/flashtransfer/BankMetadata.cpp
    src/flashtransfer/FlashMetadataStorage.cpp)

target_include_directories(flashtransfer PUBLIC include)

target_link_libraries(flashtransfer PUBLIC etl bsp persistence)

if (BUILD_EXECUTABLE STREQUAL "unitTest")
    add_subdirectory(test)
endif ()
