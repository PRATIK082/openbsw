add_library(bspFlashDriver src/flash/PosixFlashDriver.cpp)

target_include_directories(bspFlashDriver PUBLIC include)

target_link_libraries(bspFlashDriver PUBLIC bsp)
