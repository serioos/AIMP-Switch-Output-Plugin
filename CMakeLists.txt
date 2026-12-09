cmake_minimum_required(VERSION 3.16)
project(aimp_audio_switcher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link MSVC runtime statically (/MT in Release, /MTd in Debug) so the plugin DLL
# has zero external Visual C++ Redistributable dependencies on Windows.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Path to AIMP SDK C++ headers (Sources/Cpp from the official AIMP SDK archive)
set(AIMP_SDK_DIR "${CMAKE_SOURCE_DIR}/sdk" CACHE PATH "Path to AIMP SDK C++ headers (apiPlugin.h, apiCore.h, etc.)")

if(NOT EXISTS "${AIMP_SDK_DIR}/apiPlugin.h")
    message(FATAL_ERROR
        "AIMP SDK headers not found in '${AIMP_SDK_DIR}'.\n"
        "Download the official AIMP SDK from https://aimp.ru/?do=download&os=windows&cat=sdk\n"
        "and extract Sources/Cpp/* into '${CMAKE_SOURCE_DIR}/sdk' (or pass -DAIMP_SDK_DIR=<path>)."
    )
endif()

add_library(aimp_audio_switcher SHARED
    src/Plugin.cpp
    src/Plugin.h
    src/AudioEngine.cpp
    src/AudioEngine.h
    src/Config.cpp
    src/Config.h
    src/OptionsFrame.cpp
    src/OptionsFrame.h
    src/AimpHelpers.h
    src/aimp_audio_switcher.def
)

target_include_directories(aimp_audio_switcher PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${AIMP_SDK_DIR}"
)

target_compile_definitions(aimp_audio_switcher PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(aimp_audio_switcher PRIVATE
    ole32
    uuid
    comctl32
    uxtheme
    advapi32
    user32
    gdi32
)

# Output DLL without 'lib' prefix
set_target_properties(aimp_audio_switcher PROPERTIES
    PREFIX ""
    OUTPUT_NAME "aimp_audio_switcher"
)

if(MSVC)
    target_compile_options(aimp_audio_switcher PRIVATE /W4 /utf-8)
endif()
