# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_executable(ddsTest
    src/dds/PubSubTest.cpp
    src/dds/RtpsCodecTest.cpp
)

target_link_libraries(ddsTest PRIVATE dds gmock_main)

gtest_discover_tests(ddsTest PROPERTIES LABELS "ddsTest")
