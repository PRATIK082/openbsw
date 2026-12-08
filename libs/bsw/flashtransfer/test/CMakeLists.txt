add_executable(
    flashtransferTest src/flashtransfer/FlashTransferSessionTest.cpp)

target_link_libraries(flashtransferTest PRIVATE flashtransfer gmock_main)

gtest_discover_tests(flashtransferTest PROPERTIES LABELS "flashtransferTest")
