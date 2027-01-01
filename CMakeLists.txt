cmake_minimum_required(VERSION 3.12)
project(AmusementPark CXX)

# -----------------------------------------------------------------------------
#  3D Amusement Park - Computer Graphics project
#  No third-party libraries: window/context (Win32 + WGL), OpenGL loader and
#  math library are part of the source code. Only system libraries are linked.
# -----------------------------------------------------------------------------
if(NOT WIN32)
    message(FATAL_ERROR "This project uses a Win32/WGL platform layer and builds on Windows only.")
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")
file(GLOB SHADERS "${CMAKE_SOURCE_DIR}/shaders/*")

add_executable(AmusementPark ${SOURCES} ${SHADERS})
set_source_files_properties(${SHADERS} PROPERTIES HEADER_FILE_ONLY TRUE)
target_include_directories(AmusementPark PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_compile_definitions(AmusementPark PRIVATE
    ASSET_ROOT="${CMAKE_SOURCE_DIR}"
    NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_link_libraries(AmusementPark PRIVATE opengl32 gdi32 user32 winmm)

if(MSVC)
    target_compile_options(AmusementPark PRIVATE /W3 /utf-8 /MP)
    set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT AmusementPark)
    set_target_properties(AmusementPark PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
else()
    target_compile_options(AmusementPark PRIVATE -Wall -O2)
    target_link_options(AmusementPark PRIVATE -static-libgcc -static-libstdc++)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        target_link_options(AmusementPark PRIVATE -Wl,--large-address-aware)   # up to 4 GB of memory
    endif()
endif()

source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${SOURCES} ${SHADERS})
