# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_executable(
    updateverifyTest
    src/updateverify/UpdateManifestTest.cpp
    src/updateverify/HmacSignatureVerifierTest.cpp
    src/updateverify/UpdateVerifierTest.cpp
    src/updateverify/BankedFlashUpdateWriterTest.cpp)

target_link_libraries(updateverifyTest PRIVATE updateverify updateverifyFlashtransfer gmock_main)

gtest_discover_tests(updateverifyTest PROPERTIES LABELS "updateverifyTest")
