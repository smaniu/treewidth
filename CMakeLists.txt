cmake_minimum_required(VERSION 3.20)
project(treewidth VERSION 2.0.0 LANGUAGES CXX)

# Default to an optimized build when the generator is single-config.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Header-only: Boost provides the flat hash map only (since 1.81); no library is linked.
find_package(Boost 1.81 REQUIRED)

# The project's own header-only code, exposed as an INTERFACE target that both
# the executable and the tests consume.
add_library(treewidth_lib INTERFACE)
target_include_directories(treewidth_lib INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/include/treewidth"
  ${Boost_INCLUDE_DIRS})
target_compile_features(treewidth_lib INTERFACE cxx_std_17)
target_compile_options(treewidth_lib INTERFACE -Wall -Wextra -Woverloaded-virtual)

# Optional AddressSanitizer + UndefinedBehaviorSanitizer build (used in CI).
option(TREEWIDTH_SANITIZE "Build with ASan/UBSan" OFF)
if(TREEWIDTH_SANITIZE)
  target_compile_options(treewidth_lib INTERFACE
    -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(treewidth_lib INTERFACE -fsanitize=address,undefined)
endif()

add_executable(treedecomp src/main.cpp)
target_link_libraries(treedecomp PRIVATE treewidth_lib)

# The profile of graphs whose core does not fit in memory, and its checker.
add_executable(profile_implicit src/profile_implicit.cpp)
target_link_libraries(profile_implicit PRIVATE treewidth_lib)
add_executable(check_order src/check_order.cpp)
target_link_libraries(check_order PRIVATE treewidth_lib)

option(TREEWIDTH_BUILD_TESTS "Build the test suite" ON)
if(TREEWIDTH_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
