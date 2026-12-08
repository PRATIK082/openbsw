# *******************************************************************************
# Copyright (c) 2026 Accenture
#
# This program and the accompanying materials are made available under the
# terms of the Apache License Version 2.0 which is available at
# https://www.apache.org/licenses/LICENSE-2.0
#
# SPDX-License-Identifier: Apache-2.0
# *******************************************************************************

add_executable(certmanagerTest
    src/certmanager/CertificateManagerTest.cpp
    src/certmanager/CertificateStoreTest.cpp
    src/certmanager/CsmSignatureVerifierTest.cpp
)

target_link_libraries(certmanagerTest PRIVATE certmanager gmock_main)

gtest_discover_tests(certmanagerTest PROPERTIES LABELS "certmanagerTest")
