add_executable(safestateTest src/safestate/SafeStateManagerTest.cpp)

target_link_libraries(safestateTest PRIVATE safestate gmock_main)

gtest_discover_tests(safestateTest PROPERTIES LABELS "safestateTest")
