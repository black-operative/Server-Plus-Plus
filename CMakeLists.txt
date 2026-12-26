cmake_minimum_required(VERSION 3.15)
project(Server++ VERSION 1.0.0)

# --- 1. Setup C++ Standard ---
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ClangD compile commands
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- 2. Default Build Type (Single-Config Generators like Ninja/Makefiles) ---
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type: Debug, Release, RelWithDebInfo" FORCE)
endif()

# --- 3. Define Sources ---
set(SOURCES
        src/main.cpp
        src/net/http_types.cpp
        src/net/resp.cpp
        src/net/route.cpp
        src/net/router.cpp
        src/net/server.cpp
        src/thread/thread_pool.cpp
        src/util/dot_env.cpp
)

# --- 4. Create Executable ---
add_executable(Server++ ${SOURCES})

# --- 5. Include Directories ---
target_include_directories(
        Server++ PRIVATE
        ${CMAKE_SOURCE_DIR}/include
)

# --- 6. Strict Warnings (All Configs) ---
option(SERVER_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)

set(SERVER_CXX_WARNINGS
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
        -Wsign-conversion
        -Wnon-virtual-dtor
        -Wold-style-cast
        -Wnull-dereference
        -Wdouble-promotion
        -Wformat=2
        -Wformat-security
        -Wimplicit-fallthrough
        -Woverloaded-virtual
        -Wduplicated-cond
        -Wduplicated-branches
        -Wlogical-op
)

if(SERVER_WARNINGS_AS_ERRORS)
    list(APPEND SERVER_CXX_WARNINGS -Werror)
endif()

target_compile_options(Server++ PRIVATE ${SERVER_CXX_WARNINGS})

# --- 7. Per-Config Optimization, Fortification & Stack Checks ---
target_compile_options(Server++ PRIVATE
        # Debug: symbols, no optimization, light libstdc++ assertions + stack canary
        $<$<CONFIG:Debug>:-O0 -g3 -D_GLIBCXX_ASSERTIONS -fstack-protector-strong -fstack-clash-protection>

        # Release / RelWithDebInfo: fortification requires -O1+ (use -O2 here)
        $<$<CONFIG:Release,RelWithDebInfo>:-O2 -DNDEBUG -D_FORTIFY_SOURCE=2 -D_GLIBCXX_ASSERTIONS -fstack-protector-strong -fstack-clash-protection>

        # Extra debug info for RelWithDebInfo
        $<$<CONFIG:RelWithDebInfo>:-g>
)

# Hardened linking for Release / RelWithDebInfo (RELRO + NOW binding)
target_link_options(Server++ PRIVATE
        $<$<CONFIG:Release,RelWithDebInfo>:-Wl,-z,relro,-z,now>
)