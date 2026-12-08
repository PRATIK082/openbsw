# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

find_package(Threads REQUIRED)

add_executable(multicoreTest src/multicore/CoreManagerTest.cpp
                             src/multicore/CrossCoreQueueTest.cpp)

target_link_libraries(multicoreTest PRIVATE multicore gmock_main
                                            Threads::Threads)

gtest_discover_tests(multicoreTest PROPERTIES LABELS "multicoreTest")
