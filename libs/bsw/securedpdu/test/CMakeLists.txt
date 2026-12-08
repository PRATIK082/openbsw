add_executable(securedpduTest src/securedpdu/SecuredPduTest.cpp)

target_link_libraries(securedpduTest PRIVATE securedpdu gmock_main)

gtest_discover_tests(securedpduTest PROPERTIES LABELS "securedpduTest")
