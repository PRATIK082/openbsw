# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_library(wwhobd
    src/wwhobd/InMemoryWwhObdDataProvider.cpp
    src/wwhobd/WwhObdDtc.cpp
    src/wwhobd/WwhObdServiceHandler.cpp
)

target_include_directories(wwhobd PUBLIC include)

target_link_libraries(wwhobd PUBLIC etl)

if (BUILD_EXECUTABLE STREQUAL "unitTest")
    add_subdirectory(test)
endif ()
