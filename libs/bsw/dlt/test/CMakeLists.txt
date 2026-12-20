add_executable(dltTest src/dlt/DltTest.cpp)

target_link_libraries(dltTest PRIVATE dlt gmock_main)

gtest_discover_tests(dltTest PROPERTIES LABELS "dltTest")
