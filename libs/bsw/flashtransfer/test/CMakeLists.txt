add_executable(
    flashtransferTest
    src/flashtransfer/BankedFlashManagerTest.cpp
    src/flashtransfer/FlashTransferSessionTest.cpp
    src/flashtransfer/FlashDriverSinkTest.cpp)

target_link_libraries(flashtransferTest PRIVATE flashtransfer bspMock gmock_main)

gtest_discover_tests(flashtransferTest PROPERTIES LABELS "flashtransferTest")
