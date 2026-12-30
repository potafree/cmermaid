cmake_minimum_required(VERSION 3.16)
project(cmermaid VERSION 0.1.0 LANGUAGES C)

include(GNUInstallDirs)
include(CTest)

option(CMERMAID_BUILD_TESTS "Build CMermaid unit tests and benchmarks" OFF)

add_library(cmermaid STATIC
  src/mermaid_api.c
  src/mermaid_parser.c
  src/mermaid_layout.c
  src/mermaid_emit.c
)
add_library(cmermaid::cmermaid ALIAS cmermaid)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
target_compile_features(cmermaid PUBLIC c_std_99)
if(NOT WIN32)
  target_link_libraries(cmermaid PRIVATE m)
endif()
set_target_properties(cmermaid PROPERTIES
  C_STANDARD 99
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
  POSITION_INDEPENDENT_CODE ON
  PUBLIC_HEADER include/cmermaid.h
)

target_include_directories(cmermaid
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(cmermaid PRIVATE
    -Wall
    -Wextra
    -Wpedantic
  )
elseif(MSVC)
  target_compile_options(cmermaid PRIVATE /W4)
endif()

install(TARGETS cmermaid
  EXPORT cmermaidTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(EXPORT cmermaidTargets
  FILE cmermaidTargets.cmake
  NAMESPACE cmermaid::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cmermaid
)

if(CMERMAID_BUILD_TESTS)
  add_executable(cmermaid_tests tests/cmermaid_test.c)
  target_link_libraries(cmermaid_tests PRIVATE cmermaid)
  target_compile_features(cmermaid_tests PRIVATE c_std_99)
  if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(cmermaid_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()

  add_executable(cmermaid_bench bench/cmermaid_bench.c)
  target_link_libraries(cmermaid_bench PRIVATE cmermaid)
  target_compile_features(cmermaid_bench PRIVATE c_std_99)
  if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(cmermaid_bench PRIVATE -Wall -Wextra -Wpedantic)
  endif()

  set(CMERMAID_TEST_CASES
    directions_td_tb_graph_default
    directions_bt_lr_rl
    all_node_shapes
    labels_quoted_multiline_utf8
    edge_styles_arrows_and_labels
    chains_fanout_and_invisible_edges
    subgraphs_nested_and_cross_edges
    empty_subgraph_referenced_by_edge
    styling_classes_and_accent_roles
    cycles_and_self_loops
    unsupported_diagram_kinds
    malformed_and_hostile_inputs
    input_size_and_count_limits
    custom_measure_callback_and_nonfinite_guard
    options_defaults_and_clamping
    determinism_byte_exact
    bounds_and_arena_invariants
    c99_header_and_null_safety
    orthogonal_routing
    compound_routing
    compound_spine_and_feedback
    compound_presentation_modes
  )

  foreach(TEST_CASE IN LISTS CMERMAID_TEST_CASES)
    add_test(NAME "${TEST_CASE}" COMMAND cmermaid_tests "${TEST_CASE}")
  endforeach()
endif()
