cmake_minimum_required(VERSION 3.16)
project(processmanager VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

include(FetchContent)

# nlohmann/json (header-only)
FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# Google Test
FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
    GIT_SHALLOW    TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# ── Data layer (Phase 1 + 3) ─────────────────────────────────────────────────
add_library(processmanager_data STATIC
    src/proc/proc_reader.cpp
    src/proc/io_reader.cpp
    src/proc/system_stats.cpp
    src/proc/detail_reader.cpp
    src/proc/process_manager.cpp
    src/proc/throttler.cpp
    src/config/config.cpp
)
target_include_directories(processmanager_data PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(processmanager_data PUBLIC nlohmann_json::nlohmann_json)

# ── Main executable (Phase 2) ─────────────────────────────────────────────────
find_package(Curses REQUIRED)
find_library(NCURSESW_LIB NAMES ncursesw ncurses REQUIRED)

add_executable(processmanager
    src/main.cpp
    src/ui/tui.cpp
    src/ui/theme.cpp
    src/ui/header.cpp
    src/ui/process_list.cpp
    src/ui/detail_view.cpp
    src/ui/action_bar.cpp
)
target_include_directories(processmanager PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CURSES_INCLUDE_DIRS}
)
target_link_libraries(processmanager PRIVATE
    processmanager_data
    ${NCURSESW_LIB}
)
target_compile_definitions(processmanager PRIVATE
    PROCESSMANAGER_VERSION="${PROJECT_VERSION}"
)

# ── Install ───────────────────────────────────────────────────────────────────
install(TARGETS processmanager RUNTIME DESTINATION bin)

# ── Tests ─────────────────────────────────────────────────────────────────────
enable_testing()
add_subdirectory(tests)
