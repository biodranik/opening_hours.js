cmake_minimum_required(VERSION 3.20)
project(opening_hours VERSION 1.0.0 LANGUAGES CXX)

# Require C++23
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(BUILD_TESTS "Build unit tests" ON)
option(BUILD_EXAMPLES "Build example programs" OFF)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# Main library
add_library(opening_hours
    src/tokenizer.cpp
    src/parser.cpp
    src/evaluator.cpp
    src/holidays.cpp
    src/opening_hours.cpp
)

target_include_directories(opening_hours
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

# For std::format and other C++23 features
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(opening_hours PRIVATE -stdlib=libc++)
    target_link_options(opening_hours PRIVATE -stdlib=libc++)
endif()

# Install rules
include(GNUInstallDirs)

install(TARGETS opening_hours
    EXPORT opening_hours-targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(EXPORT opening_hours-targets
    FILE opening_hours-config.cmake
    NAMESPACE opening_hours::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/opening_hours
)

# Tests
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Examples
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# Tools
add_executable(parse_test tools/parse_test.cpp)
target_link_libraries(parse_test PRIVATE opening_hours)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(parse_test PRIVATE -stdlib=libc++)
    target_link_options(parse_test PRIVATE -stdlib=libc++)
endif()
