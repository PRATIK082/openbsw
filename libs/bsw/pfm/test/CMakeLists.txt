add_executable(pfmTest src/pfm/ProgramFlowMonitorTest.cpp)

target_link_libraries(pfmTest PRIVATE pfm gmock_main)

gtest_discover_tests(pfmTest PROPERTIES LABELS "pfmTest")
