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
    updateverify
    src/updateverify/UpdateManifest.cpp
    src/updateverify/HmacSignatureVerifier.cpp
    src/updateverify/InMemoryRollbackCounterStorage.cpp
    src/updateverify/UpdateVerifier.cpp)

target_include_directories(updateverify PUBLIC include)

target_link_libraries(updateverify PUBLIC csm)

# Optional integration with the banked flash manager. Kept as a separate
# library so the core verifier does not pull in the BSP flash stack.
add_library(updateverifyFlashtransfer src/updateverify/BankedFlashUpdateWriter.cpp)

target_link_libraries(updateverifyFlashtransfer PUBLIC updateverify flashtransfer)

if (BUILD_EXECUTABLE STREQUAL "unitTest")
    add_subdirectory(test)
endif ()
