cmake_minimum_required(VERSION 3.12)
project(wows-depack-fuse VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Options
option(DEBUG  "Compile with debug symbols" OFF)
option(STATIC "Compile statically"         OFF)

if(DEBUG)
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O0 -g")
  set(CMAKE_BUILD_TYPE Debug)
endif()

# FUSE3 via pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(FUSE3 REQUIRED fuse3)

# wows-depack: prefer the bundled subdir so we always get the latest API
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/wows-depack/CMakeLists.txt")
    message(STATUS "Using bundled wows-depack from wows-depack/")
    # Suppress wows-depack's own install/test/doc targets from polluting the
    # top-level build unless explicitly requested.
    set(BUILD_TESTS   OFF CACHE BOOL "" FORCE)
    set(BUILD_DOC     OFF CACHE BOOL "" FORCE)
    add_subdirectory(wows-depack EXCLUDE_FROM_ALL)
    set(WOWS_DEPACK_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/wows-depack/inc")
    set(WOWS_DEPACK_LIBRARY wows-depack)
else()
    find_path(WOWS_DEPACK_INCLUDE_DIR
        NAMES wows-depack.h
        PATHS /usr/include /usr/local/include
        DOC "Path to wows-depack.h")
    find_library(WOWS_DEPACK_LIBRARY
        NAMES wows-depack
        PATHS /usr/lib /usr/local/lib
        DOC "Path to libwows-depack")
    if(NOT WOWS_DEPACK_INCLUDE_DIR OR NOT WOWS_DEPACK_LIBRARY)
        message(FATAL_ERROR
            "wows-depack not found. "
            "Either place the source in wows-depack/ or install the library.")
    endif()
    message(STATUS "Found wows-depack headers : ${WOWS_DEPACK_INCLUDE_DIR}")
    message(STATUS "Found wows-depack library : ${WOWS_DEPACK_LIBRARY}")
endif()

add_executable(wows-fuse src/wows_fuse.c)

target_include_directories(wows-fuse PRIVATE
    ${FUSE3_INCLUDE_DIRS}
    ${WOWS_DEPACK_INCLUDE_DIR}
)

target_compile_options(wows-fuse PRIVATE
    ${FUSE3_CFLAGS_OTHER}
    -Wall
    -Wextra
)

target_link_libraries(wows-fuse PRIVATE
    ${FUSE3_LIBRARIES}
    ${WOWS_DEPACK_LIBRARY}
)

if(NOT BIN_INSTALL_DIR)
  set(BIN_INSTALL_DIR bin)
endif()

install(TARGETS wows-fuse DESTINATION ${BIN_INSTALL_DIR})
