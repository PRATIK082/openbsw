set(CSM_TEST_SOURCES src/csm/CsmTest.cpp)
if (OPENBSW_CSM_USE_MBEDTLS)
    list(APPEND CSM_TEST_SOURCES src/csm/MbedTlsCryptoServiceTest.cpp)
endif ()

add_executable(csmTest ${CSM_TEST_SOURCES})

target_link_libraries(csmTest PRIVATE csm gmock_main)

gtest_discover_tests(csmTest PROPERTIES LABELS "csmTest")
