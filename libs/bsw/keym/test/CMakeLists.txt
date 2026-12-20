add_executable(keymTest src/keym/KeyMTest.cpp)

target_link_libraries(keymTest PRIVATE keym gmock_main)

gtest_discover_tests(keymTest PROPERTIES LABELS "keymTest")
