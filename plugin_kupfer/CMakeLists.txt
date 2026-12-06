cmake_minimum_required(VERSION 3.16)
project(Waldorf_AFB16_Kupfer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(KUPFER_CORE_SRCS
    src/kupfer_dsp.cpp
    src/kupfer_gui.cpp
    ../sdk/src/afblib.c
)

# 1. Native 64-Bit VST 3.7 Plug-In (.vst3)
add_library(Waldorf_AFB16_Kupfer_VST3 SHARED
    src/kupfer_vst3.cpp
    ${KUPFER_CORE_SRCS}
)
set_target_properties(Waldorf_AFB16_Kupfer_VST3 PROPERTIES
    OUTPUT_NAME "Waldorf_AFB16_Kupfer"
    SUFFIX ".vst3"
)
target_include_directories(Waldorf_AFB16_Kupfer_VST3 PRIVATE ../sdk/include src)
target_link_libraries(Waldorf_AFB16_Kupfer_VST3 PRIVATE d2d1 dwrite user32 gdi32 ole32)

# 2. Native 64-Bit VST 2.4 Plug-In (.dll)
add_library(Waldorf_AFB16_Kupfer_VST2 SHARED
    src/kupfer_vst2.cpp
    ${KUPFER_CORE_SRCS}
)
target_include_directories(Waldorf_AFB16_Kupfer_VST2 PRIVATE ../sdk/include src)
target_link_libraries(Waldorf_AFB16_Kupfer_VST2 PRIVATE d2d1 dwrite user32 gdi32 ole32)

# 3. Standalone Desktop Synth / Matrix Workstation (.exe)
add_executable(AFB16_Kupfer_Standalone WIN32
    src/kupfer_standalone.cpp
    ${KUPFER_CORE_SRCS}
)
target_include_directories(AFB16_Kupfer_Standalone PRIVATE ../sdk/include src)
target_link_libraries(AFB16_Kupfer_Standalone PRIVATE d2d1 dwrite winmm user32 gdi32 ole32)
