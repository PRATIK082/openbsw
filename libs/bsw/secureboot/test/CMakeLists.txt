add_executable(
    securebootTest
    src/secureboot/ImageHeaderTest.cpp
    src/secureboot/SecureBootVerifierTest.cpp)

target_link_libraries(securebootTest PRIVATE secureboot gmock_main)

gtest_discover_tests(securebootTest PROPERTIES LABELS "securebootTest")
