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

# --- Database Provider Selection ---
set(SERVER_DB_PROVIDER "POSTGRES" CACHE STRING
        "Database backend to build: NONE, POSTGRES, MYSQL, MARIADB, SQLITE")
set_property(CACHE SERVER_DB_PROVIDER PROPERTY STRINGS
        NONE POSTGRES MYSQL MARIADB SQLITE)

string(TOUPPER "${SERVER_DB_PROVIDER}" SERVER_DB_PROVIDER_UPPER)

set(SERVER_ALLOWED_DB_PROVIDERS NONE POSTGRES MYSQL MARIADB SQLITE)
if(NOT SERVER_DB_PROVIDER_UPPER IN_LIST SERVER_ALLOWED_DB_PROVIDERS)
    message(FATAL_ERROR
            "Invalid SERVER_DB_PROVIDER='${SERVER_DB_PROVIDER}'. "
            "Allowed values: ${SERVER_ALLOWED_DB_PROVIDERS}")
endif()

message(STATUS "Database provider: ${SERVER_DB_PROVIDER_UPPER}")

# --- Core Dependencies ---
find_package(Threads REQUIRED)

set(DB_SOURCES "")
set(DB_LIBRARIES "")
set(DB_DEFINITIONS "")

# --- Provider-Specific Dependencies & Sources ---
if(SERVER_DB_PROVIDER_UPPER STREQUAL "POSTGRES")
    find_package(libpqxx 7.10 QUIET)
    if(libpqxx_FOUND)
        message(STATUS "Using system libpqxx ${libpqxx_VERSION} from ${libpqxx_DIR}")
    else()
        message(STATUS "libpqxx not found, fetching it")
        include(FetchContent)
        set(SKIP_BUILD_TEST ON CACHE BOOL "" FORCE)
        FetchContent_Declare(
                libpqxx
                GIT_REPOSITORY https://github.com/jtv/libpqxx.git
                GIT_TAG        7.10.1
        )
        FetchContent_MakeAvailable(libpqxx)
    endif()

    list(APPEND DB_SOURCES     src/db/providers/postgres.cpp)
    list(APPEND DB_LIBRARIES   libpqxx::pqxx)
    list(APPEND DB_DEFINITIONS SERVER_DB_POSTGRES)

elseif(SERVER_DB_PROVIDER_UPPER STREQUAL "MYSQL")
    # Stock CMake has no FindMySQL; pkg-config works cleanly across distros
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(MYSQL REQUIRED IMPORTED_TARGET mysqlclient)

    list(APPEND DB_SOURCES     src/db/providers/mysql.cpp)
    list(APPEND DB_LIBRARIES   PkgConfig::MYSQL)
    list(APPEND DB_DEFINITIONS SERVER_DB_MYSQL)

elseif(SERVER_DB_PROVIDER_UPPER STREQUAL "MARIADB")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(MARIADB REQUIRED IMPORTED_TARGET libmariadb)

    list(APPEND DB_SOURCES     src/db/providers/mariadb.cpp)
    list(APPEND DB_LIBRARIES   PkgConfig::MARIADB)
    list(APPEND DB_DEFINITIONS SERVER_DB_MARIADB)

elseif(SERVER_DB_PROVIDER_UPPER STREQUAL "SQLITE")
    # Built-in FindSQLite3 module (available since CMake 3.14)
    find_package(SQLite3 REQUIRED)

    list(APPEND DB_SOURCES     src/db/providers/sqlite.cpp)
    list(APPEND DB_LIBRARIES   SQLite::SQLite3)
    list(APPEND DB_DEFINITIONS SERVER_DB_SQLITE)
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
        ${DB_SOURCES}
)

# --- 4. Create Executable ---
add_executable(Server++ ${SOURCES})

target_link_libraries(Server++ PRIVATE Threads::Threads ${DB_LIBRARIES})
target_compile_definitions(Server++ PRIVATE ${DB_DEFINITIONS})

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