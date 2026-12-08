add_executable(bspFlashDriverTest src/flash/PosixFlashDriverTest.cpp
                                   ../src/flash/PosixFlashDriver.cpp)

target_include_directories(bspFlashDriverTest PRIVATE ../include)

target_link_libraries(bspFlashDriverTest PRIVATE bsp persistence gtest_main)

gtest_discover_tests(bspFlashDriverTest PROPERTIES LABELS "bspFlashDriverTest")
