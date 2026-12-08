# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_executable(obd2Test src/obd2/Odb2ServiceHandlerTest.cpp)

target_link_libraries(obd2Test PRIVATE obd2 obd2_faultmanager gmock_main)

gtest_discover_tests(obd2Test PROPERTIES LABELS "obd2Test")
