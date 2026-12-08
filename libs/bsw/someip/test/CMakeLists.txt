# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_executable(someipTest
    src/someip/MessageTest.cpp
    src/someip/PayloadTest.cpp
    src/someip/ServiceDiscoveryTest.cpp
    src/someip/ServiceRegistryTest.cpp
)

target_link_libraries(someipTest PRIVATE someip gmock_main)

gtest_discover_tests(someipTest PROPERTIES LABELS "someipTest")
