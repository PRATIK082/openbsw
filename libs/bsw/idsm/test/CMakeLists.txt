add_executable(idsmTest src/idsm/IdsmTest.cpp)

target_link_libraries(idsmTest PRIVATE idsm gmock_main)

gtest_discover_tests(idsmTest PROPERTIES LABELS "idsmTest")
