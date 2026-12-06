cmake_minimum_required(VERSION 3.16)
project(WaldorfAFB16_WinUSB LANGUAGES C)

set(CMAKE_C_STANDARD 11)

# 1. Modern WinUSB afb16.dll runtime (build for x64 AND/OR Win32)
add_library(afb16 SHARED
    src/afb16_winusb.c
    src/afb16.def
)
target_include_directories(afb16 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../sdk/include)
target_link_libraries(afb16 PRIVATE winusb setupapi advapi32 user32 ole32)

# 2. Static SDK loader library (afblib)
add_library(afblib STATIC
    ../sdk/src/afblib.c
)
target_include_directories(afblib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../sdk/include)

# 3. CLI Diagnostic, Calibration & Tuning Tool
add_executable(afb16_tool
    ../sdk/examples/afb_vst_example.c
)
target_link_libraries(afb16_tool PRIVATE afblib)
