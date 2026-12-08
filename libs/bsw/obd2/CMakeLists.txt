# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_library(obd2
    src/obd2/InMemoryDtcProvider.cpp
    src/obd2/InMemoryOdbDataProvider.cpp
    src/obd2/Odb2ServiceHandler.cpp
)

target_include_directories(obd2 PUBLIC include)

target_link_libraries(obd2 PUBLIC etl)

# Optional adapter to the diagnostic event manager.
add_library(obd2_faultmanager src/obd2/FaultManagerDtcProvider.cpp)

target_link_libraries(obd2_faultmanager PUBLIC obd2 faultmanager)

if (BUILD_EXECUTABLE STREQUAL "unitTest")
    add_subdirectory(test)
endif ()
