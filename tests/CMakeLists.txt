# Vendored Catch2 v2 single-header, exposed as an INTERFACE target.
add_library(catch2 INTERFACE)
target_include_directories(catch2 INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(treewidth_tests
  catch_main.cpp
  test_graph.cpp
  test_representation.cpp
  test_strategies.cpp
  test_upper.cpp
  test_profile.cpp
  test_implicit.cpp
  test_lower.cpp
  test_serialization.cpp)
target_link_libraries(treewidth_tests PRIVATE treewidth_lib catch2)

add_test(NAME treewidth_tests COMMAND treewidth_tests)

# Runs the executable itself: arguments, input files, output files, exit codes.
add_test(NAME command_line
  COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_command_line.sh" $<TARGET_FILE:treedecomp>
    "${CMAKE_CURRENT_SOURCE_DIR}/check_td.awk")
add_test(NAME command_line_implicit
  COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_command_line_implicit.sh"
    $<TARGET_FILE:profile_implicit> $<TARGET_FILE:check_order>)
