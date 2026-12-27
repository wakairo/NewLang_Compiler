cmake_minimum_required(VERSION 3.28)
project(NewLangCompiler VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang)$")
    message(FATAL_ERROR "P0 validates GCC and Clang host compilers only")
endif()
if(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND CMAKE_C_COMPILER_VERSION VERSION_LESS 14.2)
    message(FATAL_ERROR
        "GCC ${CMAKE_C_COMPILER_VERSION} can miscompile valid C (GCC PR114207). "
        "Use GCC 14.2 or later, or Clang; on Ubuntu 24.04 install gcc-14 "
        "and set CC=gcc-14.")
endif()
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.0)
    message(FATAL_ERROR "P0 CMake policy is >=3.28,<4.0")
endif()

set(NEWLANG_SANITIZER "none" CACHE STRING "none, address, or undefined")
set_property(CACHE NEWLANG_SANITIZER PROPERTY STRINGS none address undefined)
add_library(newlang_options INTERFACE)
target_compile_options(newlang_options INTERFACE
    -Wall -Wextra -Wpedantic -Werror)
if(NOT NEWLANG_SANITIZER STREQUAL "none")
    if(NOT NEWLANG_SANITIZER MATCHES "^(address|undefined)$")
        message(FATAL_ERROR "Unsupported NEWLANG_SANITIZER=${NEWLANG_SANITIZER}")
    endif()
    target_compile_options(newlang_options INTERFACE
        -fsanitize=${NEWLANG_SANITIZER} -fno-omit-frame-pointer
        -fno-sanitize-recover=all)
    target_link_options(newlang_options INTERFACE
        -fsanitize=${NEWLANG_SANITIZER} -fno-sanitize-recover=all)
endif()

option(NEWLANG_FRONTEND_ONLY "Build/check without LLVM (not the full validation gate)" OFF)
if(NEWLANG_FRONTEND_ONLY)
    message(STATUS "Frontend-only: LLVM discovery and llvm.c_api smoke omitted")
else()
    find_program(LLVM_CONFIG NAMES llvm-config-23 REQUIRED)
    execute_process(COMMAND "${LLVM_CONFIG}" --version
        OUTPUT_VARIABLE llvm_version OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    if(NOT llvm_version STREQUAL "23.1.3")
        message(FATAL_ERROR "LLVM must be exactly 23.1.3; found ${llvm_version}")
    endif()
    # A release-locked executable from bootstrap, not a system LLVM fallback.
    if(NOT DEFINED ENV{NEWLANG_SDK_ROOT} OR "$ENV{NEWLANG_SDK_ROOT}" STREQUAL "")
        message(FATAL_ERROR "Full LLVM CI needs curated NEWLANG_SDK_ROOT from .deps/activate.sh")
    endif()
    if(NOT LLVM_CONFIG STREQUAL "$ENV{NEWLANG_SDK_ROOT}/bin/llvm-config-23")
        message(FATAL_ERROR "LLVM config must come from exact curated SDK prefix")
    endif()
    execute_process(COMMAND "${LLVM_CONFIG}" --includedir
        OUTPUT_VARIABLE llvm_include OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${LLVM_CONFIG}" --libdir
        OUTPUT_VARIABLE llvm_libdir OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${LLVM_CONFIG}" --link-static
        --shared-mode core analysis
        OUTPUT_VARIABLE llvm_shared_mode OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    if(NOT llvm_shared_mode STREQUAL "static")
        message(FATAL_ERROR "Curated LLVM 23.1.3 must be static-only")
    endif()
    if(NOT EXISTS "${llvm_include}/llvm-c/Core.h"
            OR NOT EXISTS "${llvm_include}/llvm-c/Analysis.h"
            OR NOT EXISTS "${llvm_libdir}/libLLVMCore.a")
        message(FATAL_ERROR "Curated LLVM C API static headers/archives missing")
    endif()
    execute_process(COMMAND "${LLVM_CONFIG}" --link-static
        --libs core analysis --system-libs
        OUTPUT_VARIABLE llvm_static_flags OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    separate_arguments(llvm_static_libraries NATIVE_COMMAND
        "${llvm_static_flags}")
    if(NOT llvm_static_libraries)
        message(FATAL_ERROR "Curated LLVM static link closure is empty")
    endif()
    # Only the LLVM C API infrastructure smoke needs the host C++ linker.
    # Production source/checker/backend still compile as strict C17.
    enable_language(CXX)
    add_library(newlang_llvm INTERFACE)
    target_include_directories(newlang_llvm INTERFACE "${llvm_include}")
    target_link_directories(newlang_llvm INTERFACE "${llvm_libdir}")
    target_link_libraries(newlang_llvm INTERFACE ${llvm_static_libraries})
    message(STATUS "LLVM C API ${llvm_version}: curated static LLVM via ${LLVM_CONFIG}")
endif()

add_library(newlang_diagnostic STATIC src/diagnostic.c)
target_include_directories(newlang_diagnostic PUBLIC include)
target_link_libraries(newlang_diagnostic PUBLIC newlang_options)
add_library(newlang_source STATIC src/source.c)
target_include_directories(newlang_source PUBLIC include)
target_link_libraries(newlang_source PUBLIC newlang_options)
add_library(newlang_lexer STATIC src/lexer.c)
target_link_libraries(newlang_lexer PUBLIC newlang_source)
add_library(newlang_syntax STATIC src/syntax.c)
target_link_libraries(newlang_syntax PUBLIC newlang_source)
add_library(newlang_parser STATIC src/parser.c)
target_link_libraries(newlang_parser PUBLIC newlang_syntax newlang_lexer newlang_diagnostic)
add_library(newlang_checked STATIC src/checked.c)
target_link_libraries(newlang_checked PUBLIC newlang_syntax)
add_library(newlang_semantic STATIC src/copy_body.c src/if_field.c src/array4.c src/integer_guard.c src/usize_addition.c src/semantic.c src/same_continuation.c src/value_lists.c src/frozen_copy.c src/linear_facts.c src/semantic_check.c src/unchecked_ref_internal.c src/h_origin_internal.c src/recursive_type.c src/allocated_node.c src/allocated_join.c src/captured_closure.c src/node_join.c src/node_links.c src/packet_fork.c src/fixed_field.c src/sum.c src/raw_storage.c src/function_body.c src/typed_owner.c src/custody.c src/control.c)
target_link_libraries(newlang_semantic PUBLIC newlang_checked newlang_diagnostic newlang_parser)
add_library(newlang_checked_c_node STATIC src/checked_c_node.c src/checked_c_five.c
    src/readonly_u8_consumer_internal.c src/c17_division_usize.c)
target_link_libraries(newlang_checked_c_node PUBLIC newlang_semantic)
# The compiler names itself in what it generates by the hash of its sources.
file(GLOB NEWLANG_IDENTITY_SOURCES CONFIGURE_DEPENDS
    src/*.c src/*.h include/newlang/*.h)
set(NEWLANG_IDENTITY_HEADER
    "${CMAKE_CURRENT_BINARY_DIR}/identity/newlang_source_identity.h")
add_custom_command(OUTPUT "${NEWLANG_IDENTITY_HEADER}"
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DOUTPUT=${NEWLANG_IDENTITY_HEADER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/source_identity.cmake"
    DEPENDS ${NEWLANG_IDENTITY_SOURCES} cmake/source_identity.cmake
    VERBATIM)
add_executable(newlangc src/main.c "${NEWLANG_IDENTITY_HEADER}")
target_include_directories(newlangc PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/identity")
target_compile_definitions(newlangc PRIVATE NEWLANG_HAVE_SOURCE_IDENTITY)
target_link_libraries(newlangc PRIVATE newlang_checked_c_node newlang_semantic newlang_diagnostic)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)
    # Older tests compare generated C with bytes reviewed before the GCC guard.
    set(NEWLANG_BEFORE_GCC_GUARD "${CMAKE_CURRENT_BINARY_DIR}/newlangc-before-gcc-guard")
    foreach(target newlangc newlangc_p534)
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${target}-before-gcc-guard"
            CONTENT "#!/bin/sh
exec '${Python3_EXECUTABLE}' '${CMAKE_CURRENT_SOURCE_DIR}/tests/p2443/before_guard.py' '$<TARGET_FILE:${target}>' \"$@\"
" FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ WORLD_READ)
    endforeach()
    # The OOM-only adapter shares the frozen harness's phase state.
    function(newlang_add_registration_oom target harness hit_flag)
        add_executable(${target} tests/support/function_unit_oom_wrap.c)
        target_compile_definitions(${target} PRIVATE
            NL_TEST_OOM_HARNESS="../${harness}"
            NL_TEST_REGISTRATION_FAULT_REACHED=${hit_flag})
        target_link_options(${target} PRIVATE
            -Wl,--wrap=nl_semantic_register_function_unit
            -Wl,--wrap=nl_semantic_register_function_unit_with_path)
    endfunction()
    include(tests/p1507/CMakeLists.txt)
    include(tests/p1517/CMakeLists.txt)
    include(tests/p1529/CMakeLists.txt)
    include(tests/p1531/CMakeLists.txt)
    include(tests/p1535/CMakeLists.txt)
    include(tests/p1539/CMakeLists.txt)
    include(tests/p1544/CMakeLists.txt)
    include(tests/p1549/CMakeLists.txt)
    include(tests/p1554/CMakeLists.txt)
    include(tests/p1561/CMakeLists.txt)
    include(tests/p1567/CMakeLists.txt)
    include(tests/p1572/CMakeLists.txt)
    include(tests/p1579/CMakeLists.txt)
    include(tests/p1587/CMakeLists.txt)
    include(tests/p1592/CMakeLists.txt)
    include(tests/p1596/CMakeLists.txt)
    include(tests/p1598/CMakeLists.txt)
    include(tests/p1605/CMakeLists.txt)
    include(tests/p1605_copy/CMakeLists.txt)
    include(tests/p1615/CMakeLists.txt)
    include(tests/p1623/CMakeLists.txt)
    include(tests/p1628/CMakeLists.txt)
    include(tests/p1632/CMakeLists.txt)
    include(tests/p1638/CMakeLists.txt)
    include(tests/p1643/CMakeLists.txt)
    include(tests/p1645/CMakeLists.txt)
    include(tests/p1654/CMakeLists.txt)
    include(tests/p1673/CMakeLists.txt)
    include(tests/p1682/CMakeLists.txt)
    include(tests/p1687/CMakeLists.txt)
    include(tests/p1694/CMakeLists.txt)
    include(tests/p1492/CMakeLists.txt)
    include(tests/p1699/CMakeLists.txt)
    include(tests/p1703/CMakeLists.txt)
    include(tests/p1707/CMakeLists.txt)
    include(tests/p1712/CMakeLists.txt)
    include(tests/p1718/CMakeLists.txt)
    include(tests/p1722/CMakeLists.txt)
    include(tests/p1726/CMakeLists.txt)
    include(tests/p1730/CMakeLists.txt)
    include(tests/p1734/CMakeLists.txt)
    include(tests/p1738/CMakeLists.txt)
    include(tests/p1745/CMakeLists.txt)
    include(tests/p1499/CMakeLists.txt)
    include(tests/p1208/CMakeLists.txt)
    include(tests/p1217/CMakeLists.txt)
    include(tests/p1217/c275/CMakeLists.txt)
    include(tests/p1217/c276/CMakeLists.txt)
    include(tests/p1248/CMakeLists.txt)
    include(tests/p1253/CMakeLists.txt)
    include(tests/p1260/CMakeLists.txt)
    include(tests/p1272/CMakeLists.txt)
    include(tests/p1280/CMakeLists.txt)
    include(tests/p1291/CMakeLists.txt)
    include(tests/p1295/CMakeLists.txt)
    include(tests/p1299/CMakeLists.txt)
    include(tests/p1304/CMakeLists.txt)
    include(tests/p1312/CMakeLists.txt)
    include(tests/p1318/CMakeLists.txt)
    include(tests/p1323/CMakeLists.txt)
    include(tests/p1326/CMakeLists.txt)
    include(tests/p1329/CMakeLists.txt)
    include(tests/p1332/CMakeLists.txt)
    include(tests/p1387/CMakeLists.txt)
    include(tests/p1393/CMakeLists.txt)
    include(tests/p1408/CMakeLists.txt)
    include(tests/p1412/CMakeLists.txt)
    include(tests/p1420/CMakeLists.txt)
    include(tests/p1426/CMakeLists.txt)
    include(tests/p1435/CMakeLists.txt)
    include(tests/p1436/CMakeLists.txt)
    include(tests/p1441/CMakeLists.txt)
    include(tests/p1446/CMakeLists.txt)
    include(tests/p1451/CMakeLists.txt)
include(tests/p1455/CMakeLists.txt)
    include(tests/p1463/CMakeLists.txt)
    include(tests/p1471/CMakeLists.txt)
    include(tests/p1472/CMakeLists.txt)
    include(tests/p1481/CMakeLists.txt)
    # P930 diagnostic-only wrappers: production libraries/CLI remain unchanged.
    add_executable(p930_observe tests/p930/observe.c)
    add_executable(p930_oom tests/p930/observe.c)
    target_compile_definitions(p930_oom PRIVATE P930_OOM=1)
    foreach(p930_target p930_observe p930_oom)
        target_link_libraries(${p930_target} PRIVATE newlang_semantic newlang_parser)
        target_link_options(${p930_target} PRIVATE -Wl,--wrap=nl_body_create_span
            -Wl,--wrap=nl_if_field_prepare)
    endforeach()
    target_link_options(p930_oom PRIVATE -Wl,--wrap=calloc -Wl,--wrap=malloc)
    set(p930_sources "${CMAKE_CURRENT_SOURCE_DIR}/tests/p930/sources")
    add_test(NAME p930_live_pre_if.unit COMMAND p930_observe positive "${p930_sources}")
    add_test(NAME p930_order_root_negative.unit COMMAND p930_observe negative "${p930_sources}")
    add_test(NAME p930_prepare_oom.unit COMMAND p930_oom oom "${p930_sources}")
    add_test(NAME p930_ordinary_cli.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p930/cli.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p930")
    # SPECULATIVE PR533 opt-in: default compiler/parser stay OFF. Test-only
    # rebuild of the SAME parser exercises Production semantics/owned/C17.
    add_executable(p718_gate_test tests/p718/gate_test.c)
    target_link_libraries(p718_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p718_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p718_if_return_proof_oom.unit COMMAND p718_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p718/return_false.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p718/continue_false.nl")
    add_test(NAME p2143_if_field.integration COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2143/field_branches.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p718_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2146_owned tests/p2146/owned.c)
    target_link_libraries(p2146_owned PRIVATE newlang_semantic)
    target_link_options(p2146_owned PRIVATE -Wl,--wrap=calloc)
    add_test(NAME p2146_scoped_ref_copy.integration COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2146/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2146_owned>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2150_owned tests/p2150/owned.c)
    target_link_libraries(p2150_owned PRIVATE newlang_semantic)
    add_test(NAME p2150_product_formal.integration COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2150/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2150_owned>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2150_product_formal_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2150/source/positional.nl")
    add_executable(p2155_owned tests/p2155/owned.c)
    target_link_libraries(p2155_owned PRIVATE newlang_semantic)
    add_test(NAME p2155_product_result_and_change.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/run.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p2155_owned>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2155_product_result_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/source/result-and-replace.nl")
    add_test(NAME p2155_applied_product_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/source/applied-call.nl")
    add_executable(p2155_places tests/p2155/places.c)
    target_include_directories(p2155_places PRIVATE src)
    target_link_libraries(p2155_places PRIVATE newlang_semantic)
    target_link_options(p2155_places PRIVATE -Wl,--wrap=nl_fixed_change)
    add_test(NAME p2155_nested_place_state.unit COMMAND p2155_places
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/source/descendant-replace.nl")
    add_test(NAME p2155_nested_product_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/source/descendant-replace.nl")
    add_executable(p2167_owned tests/p2167/owned.c)
    target_include_directories(p2167_owned PRIVATE src)
    target_link_libraries(p2167_owned PRIVATE newlang_semantic)
    add_test(NAME p2167_copy_product_join_owned.unit COMMAND p2167_owned
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2167/source/nested-change.nl")
    add_test(NAME p2167_copy_product_join.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2167/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "ordinary-if-native")
    add_test(NAME p2167_copy_product_join_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/source/product-if.nl")
    add_executable(p2175_owned tests/p2175/owned.c)
    target_include_directories(p2175_owned PRIVATE src)
    target_link_libraries(p2175_owned PRIVATE newlang_semantic)
    target_link_options(p2175_owned PRIVATE -Wl,--wrap=nl_fixed_change -Wl,--wrap=realloc)
    add_test(NAME p2175_ordinary_if_edges_owned.unit COMMAND p2175_owned
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/r-trial8-check-if/unilateral.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/r-trial8-check-if/two-normal.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/return-both-updates.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p713/wrong_root.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p713/wrong_field.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1152/sources/82-different-child-control.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1079/sources-v3/negative_different_IF_roots.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-caller-change.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-sequential-change.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-caller-change.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-mixed-sibling.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-disjoint-roots.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-three-fields.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-one-field.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-four-fields.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-unchanged-arm.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-three-targets.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-two-children.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-usize-field.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-unit.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-bool-field.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-three-fields.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/normal-three-fields.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-unit.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-distinct-types.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-unchanged-edges.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-scalar-comparison.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-scalar-families.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-scalar-comparison.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-scalars.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/two-normal-scalar-comparison.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/two-normal-scalars.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-local-scalars.nl")
    add_test(NAME p2175_all_return_caller_change_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-caller-change.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-sequential-change.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-caller-change.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-mixed-sibling.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-disjoint-roots.nl")
    add_test(NAME p2175_copy_product_metadata_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-unchanged-arm.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-three-targets.nl")
    add_test(NAME p2175_mixed_return_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-unit.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-distinct-types.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-unchanged-edges.nl")
    add_test(NAME p2175_mixed_scalar_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-scalar-comparison.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-scalar-families.nl")
    add_test(NAME p2175_all_return_scalar_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-scalar-comparison.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-scalars.nl")
    add_test(NAME p2175_two_normal_scalar_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/two-normal-scalar-comparison.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/two-normal-scalars.nl")
    add_test(NAME p2175_mixed_local_scalar_rollback.unit
        COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-local-scalars.nl")
    add_test(NAME p2175_ordinary_if_edges.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2177/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "$<TARGET_FILE:p694_fault_test>")
    add_test(NAME p2177_frozen_if_native.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2177/replay.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2186_entry_gate tests/p2186/entry_gate.c)
    target_link_libraries(p2186_entry_gate PRIVATE newlang_checked_c_node newlang_semantic)
    target_compile_options(p2186_entry_gate PRIVATE -UNDEBUG)
    target_link_options(p2186_entry_gate PRIVATE
        -Wl,--wrap=nl_semantic_check_expression -Wl,--wrap=nl_checked_destroy
        -Wl,--wrap=nl_quantity_usize_body_at -Wl,--wrap=nl_division_usize_c17
        -Wl,--wrap=nl_remainder_usize_c17 -Wl,--wrap=nl_quantity_usize_c17)
    add_test(NAME p2186_entry_evidence.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/entry_gate.py"
        "$<TARGET_FILE:p2186_entry_gate>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/entry.nl")
    add_test(NAME p2186_ordinary_control.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/ordinary.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2095_scoped_return_predicate.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2095/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p718_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" trial9)
    add_test(NAME p2103_scoped_return_prewrite_copy.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2103/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p718_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" trial9)
    add_test(NAME p2106_dual_difference_guard.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2106/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p718_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" trial9)
    add_test(NAME p2109_scan_cursor_guard.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2109/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p718_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2112_scan_staged_copy.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2112/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p718_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2119_owned tests/p2119/owned.c)
    target_link_libraries(p2119_owned PRIVATE newlang_semantic)
    target_link_options(p2119_owned PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p2119_nominal_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2119/reading.nl")
    add_test(NAME p2119_nominal_whole_copy.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2119/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2119_owned>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2127_probe tests/p2127/probe.c)
    target_link_libraries(p2127_probe PRIVATE newlang_checked_c_node newlang_semantic)
    target_compile_options(p2127_probe PRIVATE -fno-pie)
    target_link_options(p2127_probe PRIVATE -no-pie
        -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p2127_nominal_usize_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2127/mixed.nl")
    add_test(NAME p2127_nominal_usize_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2127/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2127_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2127_registration tests/p2127/registration.c)
    target_include_directories(p2127_registration PRIVATE tests/support)
    target_link_libraries(p2127_registration PRIVATE newlang_semantic)
    add_test(NAME p2127_nominal_target_registration.unit COMMAND p2127_registration)
    add_test(NAME p2137_copy_call_native.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2137/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2137_copy_call_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2137/nested.nl")
    add_test(NAME p2143_if_value.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2143/value_branches.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2140_quantity_if_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2140/composed.nl")
    add_test(NAME p2143_if_byte_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2143/byte-actual.nl")
    add_executable(p728_gate_test tests/p728/gate_test.c)
    target_link_libraries(p728_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p728_unit_statement_proof.unit COMMAND p728_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p728/brake_false.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p728/valve_true.nl")
    # Reuse the M5 integrity/allocator-injection suite on the new P-owned
    # statement callers, without duplicating its world/replay/OOM machinery.
    add_test(NAME p728_unit_statement_history_oom.unit COMMAND p722_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p728/brake_false.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p728/valve_true.nl")
    add_executable(p728_public_probe tests/p728/public_probe.c)
    target_link_libraries(p728_public_probe PRIVATE newlang_parser newlang_semantic)
    add_test(NAME p728_unit_statement_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p728/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p728_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p728" trial9)
    add_executable(p722_gate_test tests/p722/gate_test.c)
    target_link_libraries(p722_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p722_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p722_callee_return_proof_oom.unit COMMAND p722_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p722/before_false.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p722/after_false.nl")
    add_test(NAME p722_callee_return_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p722/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p722_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p722")
    add_executable(p722_public_probe tests/p722/public_probe.c)
    target_link_libraries(p722_public_probe PRIVATE newlang_parser newlang_semantic)
    add_executable(p718_public_probe tests/p718/public_probe.c)
    target_link_libraries(p718_public_probe PRIVATE newlang_parser newlang_semantic)
    add_executable(p713_gate_test tests/p713/gate_test.c)
    target_link_libraries(p713_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p713_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p713_if_field_proof_oom.unit COMMAND p713_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p713/both_true.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p713/one_false.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p713/repeated_true.nl")
    add_test(NAME p2177_stdout_oom.unit COMMAND p713_gate_test stdout
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/r-trial8-check-if/unilateral.nl")
    add_test(NAME p713_if_field_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p713/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p713_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p713" "ordinary-if-native")
    add_executable(p713_public_probe tests/p713/public_probe.c)
    target_link_libraries(p713_public_probe PRIVATE newlang_parser newlang_semantic)
    add_executable(p706_gate_test tests/p706/gate_test.c)
    target_link_libraries(p706_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p706_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p706_proof_handoff_oom.unit COMMAND p706_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p706/settings.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p706/window.nl")
    add_test(NAME p706_ref_write_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p706/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p706_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p706")
    add_executable(p706_public_probe tests/p706/public_probe.c)
    target_link_libraries(p706_public_probe PRIVATE newlang_parser newlang_semantic)
    add_executable(p701_gate_test tests/p701/gate_test.c)
    target_link_libraries(p701_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p701_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p701_proof_rollback_oom.unit COMMAND p701_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p701/internal_one.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p701/internal_two.nl")
    add_test(NAME p701_stateful_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p701/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p701_public_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p701" trial9)
    add_executable(p701_public_probe tests/p701/public_probe.c)
    target_link_libraries(p701_public_probe PRIVATE newlang_parser newlang_semantic)
    add_library(newlang_parser_p534 STATIC src/parser.c)
    target_compile_definitions(newlang_parser_p534 PRIVATE NEWLANG_EXPERIMENTAL_OPTION_ARRAY4_SOURCE=1)
    target_link_libraries(newlang_parser_p534 PUBLIC newlang_syntax newlang_lexer newlang_diagnostic)
    add_executable(newlangc_p534 src/main.c)
    target_link_libraries(newlangc_p534 PRIVATE newlang_parser_p534 newlang_checked_c_node newlang_semantic newlang_diagnostic)
    add_executable(p572_public_probe tests/p572/public_probe.c)
    target_link_libraries(p572_public_probe PRIVATE newlang_semantic)
    add_test(NAME p572_three_node_owned.unit COMMAND p572_public_probe "${CMAKE_CURRENT_SOURCE_DIR}/tests/p572/three_originals.nl")
    add_executable(p572_fault_test tests/p572/fault_test.c)
    target_link_libraries(p572_fault_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p572_fault_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    add_test(NAME p572_three_node_fault.unit COMMAND p572_fault_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/p572/three_originals.nl")
    add_test(NAME p572_source_oom.unit COMMAND p534_semantic_gate oom "${CMAKE_CURRENT_SOURCE_DIR}/tests/p572/three_originals.nl")
    add_test(NAME p572_three_node_native.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/legacy_loan_current.py" p572
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p572_public_probe>"
        "$<TARGET_FILE:p534_semantic_gate>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p572" "${NEWLANG_SANITIZER}")
    add_executable(p791_one_probe tests/p534/public_probe.c)
    add_executable(p791_two_probe tests/p541/public_probe.c)
    add_executable(p791_issuer_oom tests/p514/gate_test.c)
    add_executable(p791_parser_oom tests/p791/parser_oom.c)
    foreach(target p791_one_probe p791_two_probe p791_issuer_oom p791_parser_oom)
        target_link_libraries(${target} PRIVATE newlang_parser newlang_semantic newlang_checked_c_node)
    endforeach()
    foreach(target p791_issuer_oom p791_parser_oom)
        target_link_options(${target} PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    endforeach()
    add_test(NAME p791_one_owned.unit COMMAND p791_one_probe "${CMAKE_CURRENT_SOURCE_DIR}/tests/p791/sources/one.nl")
    add_test(NAME p791_two_owned.unit COMMAND p791_two_probe "${CMAKE_CURRENT_SOURCE_DIR}/tests/p791/sources/two.nl")
    add_test(NAME p791_issuer_oom.unit COMMAND p791_issuer_oom oom "${CMAKE_CURRENT_SOURCE_DIR}/tests/p791/sources/two.nl")
    add_test(NAME p791_parser_oom.unit COMMAND p791_parser_oom "${CMAKE_CURRENT_SOURCE_DIR}/tests/p791/sources/two.nl")
    add_test(NAME p791_normal_cli.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p791/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p791_one_probe>" "$<TARGET_FILE:p791_two_probe>"
        "$<TARGET_FILE:p694_fault_test>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p791")
    add_executable(p2045_read_probe tests/p2045/probe.c)
    target_include_directories(p2045_read_probe PRIVATE src tests/support)
    target_link_libraries(p2045_read_probe PRIVATE newlang_parser newlang_checked_c_node)
    add_test(NAME p2045_array4_read.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2045/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2045_read_probe>" "$<TARGET_FILE:p694_fault_test>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2050_read_probe tests/p2050/probe.c)
    target_include_directories(p2050_read_probe PRIVATE src tests/support)
    target_link_libraries(p2050_read_probe PRIVATE newlang_parser newlang_checked_c_node)
    add_test(NAME p2050_array4_present.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2050/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2050_read_probe>" "$<TARGET_FILE:p694_fault_test>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2058_update_probe tests/p2058/probe.c)
    target_include_directories(p2058_update_probe PRIVATE src tests/support)
    target_link_libraries(p2058_update_probe PRIVATE newlang_parser newlang_checked_c_node)
    add_test(NAME p2058_array4_destination.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2058/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2058_update_probe>" "$<TARGET_FILE:p694_fault_test>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2058_array4_destination_rollback.unit COMMAND p791_issuer_oom oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2058/update.nl")
    add_executable(p534_public_probe tests/p534/public_probe.c)
    target_link_libraries(p534_public_probe PRIVATE newlang_parser_p534 newlang_semantic)
    add_test(NAME p534_source_owned.unit COMMAND p534_public_probe "${CMAKE_CURRENT_SOURCE_DIR}/tests/p534/original.nl")
    add_executable(p534_semantic_gate tests/p514/gate_test.c)
    target_link_libraries(p534_semantic_gate PRIVATE newlang_parser_p534 newlang_checked_c_node newlang_semantic)
    target_link_options(p534_semantic_gate PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    add_test(NAME p534_oom.unit COMMAND p534_semantic_gate oom "${CMAKE_CURRENT_SOURCE_DIR}/tests/p534/original.nl")
    add_executable(p534_fault_test tests/p534/fault_test.c)
    target_link_libraries(p534_fault_test PRIVATE newlang_parser_p534 newlang_semantic)
    target_link_options(p534_fault_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    add_test(NAME p534_issuer_fault.unit COMMAND p534_fault_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/p534/original.nl")
    add_test(NAME p534_array_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p534/native_test.py"
        "$<TARGET_FILE:newlangc_p534>" "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p534_public_probe>"
        "$<TARGET_FILE:p534_semantic_gate>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p534" "${NEWLANG_SANITIZER}")

    add_executable(p541_public_probe tests/p541/public_probe.c)
    target_link_libraries(p541_public_probe PRIVATE newlang_parser_p534 newlang_semantic)
    add_test(NAME p541_source_owned.unit COMMAND p541_public_probe "${CMAKE_CURRENT_SOURCE_DIR}/tests/p541/two_roots.nl")
    add_test(NAME p541_oom.unit COMMAND p534_semantic_gate oom "${CMAKE_CURRENT_SOURCE_DIR}/tests/p541/two_roots.nl")
    add_executable(p541_fault_test tests/p541/fault_test.c)
    target_link_libraries(p541_fault_test PRIVATE newlang_parser_p534 newlang_semantic)
    target_link_options(p541_fault_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    add_test(NAME p541_issuer_fault.unit COMMAND p541_fault_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/p541/two_roots.nl")
    add_test(NAME p541_array_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p541/native_test.py"
        "$<TARGET_FILE:newlangc_p534>" "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p541_public_probe>"
        "$<TARGET_FILE:p534_semantic_gate>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p541" "${NEWLANG_SANITIZER}")

    add_executable(p636_index_gate tests/p636/index_gate.c)
    target_link_libraries(p636_index_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p636_plain_source_indices.unit COMMAND p636_index_gate)
    add_test(NAME p636_local_arm_indices.unit COMMAND p636_index_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p630/then_true.nl")
    add_test(NAME p636_equal_arm_indices.unit COMMAND p636_index_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/same_value_local.nl")

    add_test(NAME p634_historical_hash.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p634/history/verify.py")
    add_executable(p634_ended_root_gate tests/p634/ended_root_gate.c)
    target_link_libraries(p634_ended_root_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p634_same_value_ended_root.unit COMMAND p634_ended_root_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/same_value_local.nl")
    add_test(NAME p634_unequal_ended_root.unit COMMAND p634_ended_root_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p630/both_false.nl")
    add_executable(p633_derivation_gate tests/p633/derivation_gate.c)
    target_link_libraries(p633_derivation_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p633_equal_outer_derivation.unit COMMAND p633_derivation_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/duplicate_outer.nl")
    add_test(NAME p633_local_cli.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p633/native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p628_public_probe>"
        "$<TARGET_FILE:p633_public_probe>" "$<TARGET_FILE:p517_gate_test>"
        "$<TARGET_FILE:p514_gate_test>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p633" "${NEWLANG_SANITIZER}")
    foreach(case both_false outer_true pure_true)
        add_test(NAME p633_${case}_oom.unit COMMAND p514_gate_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p630/${case}.nl")
    endforeach()
    add_executable(p633_local_gate tests/p633/local_gate.c)
    target_link_libraries(p633_local_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p633_local_same_value.unit COMMAND p633_local_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/same_value_local.nl")
    add_test(NAME p633_local_different_values.unit COMMAND p633_local_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p630/both_false.nl")
    add_test(NAME p651_cli_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p651/native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p651_gate>" "$<TARGET_FILE:p514_gate_test>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p651" "${NEWLANG_SANITIZER}")
    add_executable(p651_gate tests/p651/gate.c)
    target_link_libraries(p651_gate PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p651_gate PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p651_true_proof.unit COMMAND p651_gate "${CMAKE_CURRENT_SOURCE_DIR}/tests/p651/one_if_control.nl")
    add_test(NAME p651_false_proof.unit COMMAND p651_gate "${CMAKE_CURRENT_SOURCE_DIR}/tests/p651/false_variant.nl")
    add_test(NAME p651_oom.unit COMMAND p514_gate_test oom "${CMAKE_CURRENT_SOURCE_DIR}/tests/p651/one_if_control.nl")
    add_executable(p633_public_probe tests/p633/public_probe.c)
    target_link_libraries(p633_public_probe PRIVATE newlang_semantic)
    add_executable(p633_origin_gate tests/p633/origin_gate.c)
    target_link_libraries(p633_origin_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p633_equal_world_origin.unit COMMAND p633_origin_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/same_value_local.nl")
    add_test(NAME p633_unequal_world_origin.unit COMMAND p633_origin_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p630/both_false.nl")

    add_executable(p628_public_probe tests/p628/public_probe.c)
    target_link_libraries(p628_public_probe PRIVATE newlang_semantic)

    add_test(NAME p628_cli_pair_if.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/legacy_loan_current.py" p628
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p628_public_probe>"
        "$<TARGET_FILE:p517_gate_test>" "$<TARGET_FILE:p626_comparison_gate>"
        "$<TARGET_FILE:p514_gate_test>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p628" "${NEWLANG_SANITIZER}")
    foreach(case true false alias)
        add_test(NAME p628_${case}_oom.unit COMMAND p514_gate_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p628/pair_${case}.nl")
    endforeach()

    add_executable(p626_public_probe tests/p626/public_probe.c)
    target_link_libraries(p626_public_probe PRIVATE newlang_semantic)
    add_executable(p626_comparison_gate tests/p626/comparison_gate.c)
    target_link_libraries(p626_comparison_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p626_cli_copy_if.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p626/native_test.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p626_public_probe>"
        "$<TARGET_FILE:p508_gate_test>" "$<TARGET_FILE:p626_comparison_gate>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p626" "${NEWLANG_SANITIZER}")
    add_test(NAME p626_if_oom.unit COMMAND p508_gate_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p626/fits_true.nl")

    add_executable(p605_public_probe tests/p605/public_probe.c)
    target_link_libraries(p605_public_probe PRIVATE newlang_semantic)
    add_test(NAME p605_arithmetic_comparison.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p605/run-current.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p605_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p605_mutant_phase.unit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p605/phase_test.py"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p603/integration_test.py")
    add_executable(p603_public_probe tests/p603/public_probe.c)
    target_link_libraries(p603_public_probe PRIVATE newlang_semantic)
    add_executable(p603_gate_probe tests/p603/gate_probe.c)
    target_link_libraries(p603_gate_probe PRIVATE newlang_checked_c_node newlang_semantic)
    execute_process(COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/legacy_current_v2.py"
        "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/p1117-current"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/legacy_current_v3.py"
        "${CMAKE_CURRENT_BINARY_DIR}/p1117-current"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2177/inequality_current.py"
        "${CMAKE_CURRENT_BINARY_DIR}/p1117-current"
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2260/parser_current.py"
        "${CMAKE_CURRENT_BINARY_DIR}/p1117-current"
        COMMAND_ERROR_IS_FATAL ANY)
    add_executable(p603_comparison_test "${CMAKE_CURRENT_BINARY_DIR}/p1117-current/p603_current_v3_integer.c")
    target_include_directories(p603_comparison_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/p603")
    target_link_libraries(p603_comparison_test PRIVATE newlang_semantic)
    target_link_options(p603_comparison_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser values rollback oom)
        add_test(NAME p603_comparison_${group}.unit COMMAND p603_comparison_test ${group})
    endforeach()
    add_test(NAME p603_comparison_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/q_current.py" p603
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p603_public_probe>"
        "$<TARGET_FILE:p603_gate_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p603" "${NEWLANG_SANITIZER}")
    add_executable(p504_public_probe tests/p504/public_probe.c)
    target_link_libraries(p504_public_probe PRIVATE newlang_semantic)
    add_executable(p504_gate_probe tests/p504/gate_probe.c)
    target_link_libraries(p504_gate_probe PRIVATE newlang_checked_c_node newlang_semantic)
    add_executable(p504_equality_test "${CMAKE_CURRENT_BINARY_DIR}/p1117-current/p504_current_integer.c")
    target_include_directories(p504_equality_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/p504")
    target_link_libraries(p504_equality_test PRIVATE newlang_semantic)
    target_link_options(p504_equality_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser values rollback oom)
        add_test(NAME p504_equality_${group}.unit COMMAND p504_equality_test ${group})
    endforeach()
    add_test(NAME p504_equality_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/q_current.py" p504
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p504_public_probe>"
        "$<TARGET_FILE:p504_gate_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p504" "${NEWLANG_SANITIZER}")

    add_executable(p508_public_probe tests/p508/public_probe.c)
    target_link_libraries(p508_public_probe PRIVATE newlang_semantic)
    add_executable(p508_gate_test tests/p508/gate_test.c)
    target_link_libraries(p508_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p508_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    foreach(group poison oom)
        add_test(NAME p508_${group}.unit COMMAND p508_gate_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p508/select_true.nl")
    endforeach()
    add_test(NAME p508_copy_selection_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p508/native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p508_public_probe>"
        "$<TARGET_FILE:p508_gate_test>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p508" "${NEWLANG_SANITIZER}" trial9)
    add_executable(p514_public_probe tests/p514/public_probe.c)
    target_link_libraries(p514_public_probe PRIVATE newlang_semantic)
    # R675 independently frozen blind source, public owned, C17/native.
    add_executable(r675_public_probe tests/r675/public_probe.c)
    target_link_libraries(r675_public_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME r675_blind_source_owned_native.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/r675_current.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:r675_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    # R675 calibrated observability: status visible with normal nonverbose CTest.
    add_test(NAME r675_index1_native_or_backend4.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/r675/blind_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:r675_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "index1")
    set_tests_properties(r675_index1_native_or_backend4.integration PROPERTIES
        SKIP_RETURN_CODE 77)
    foreach(r675_negative
        negative_unknown negative_initializer_type negative_decl_type
        negative_escape negative_replace_type)
        if(r675_negative STREQUAL "negative_decl_type")
            set(r675_negative_test_name "r675_negative_decl_type_source_profile.integration")
            set(r675_runner "p2155/r675_current.py")
        else()
            set(r675_negative_test_name "r675_${r675_negative}_semantic.integration")
            set(r675_runner "r675/blind_test.py")
        endif()
        add_test(NAME ${r675_negative_test_name}
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/${r675_runner}"
            "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:r675_public_probe>"
            "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${r675_negative}")
    endforeach()
    # P671 retained bounded nominal field eligibility regression evidence.
    add_executable(p671_public_probe tests/p671/public_probe.c)
    target_link_libraries(p671_public_probe PRIVATE newlang_semantic newlang_parser)
    add_executable(p671_fragment_probe tests/p671/fragment_probe.c)
    target_link_libraries(p671_fragment_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p671_other_fragment.unit COMMAND p671_fragment_probe)
    foreach(case packet_stamp route_stamp pair_control)
        add_test(NAME p671_${case}.integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p671/native.py"
            "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p671_public_probe>"
            "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${case}.nl")
    endforeach()
    foreach(case packet_stamp route_stamp)
        add_test(NAME p671_${case}_oom.unit COMMAND p514_gate_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p670/${case}.nl")
    endforeach()
    add_test(NAME p671_negative.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p671/negative.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p514_gate_test>")

    add_executable(p694_fault_test tests/p694/fault_test.c)
    target_link_libraries(p694_fault_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p694_fault_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_diagnostic_render
        -Wl,--wrap=mkstemp -Wl,--wrap=fdopen -Wl,--wrap=fflush -Wl,--wrap=fclose -Wl,--wrap=rename)
    add_test(NAME p694_named_output.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p694/native.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:newlangc_p534>" "$<TARGET_FILE:p694_fault_test>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p694")

    add_executable(p688_public_probe tests/p688/public_probe.c)
    target_include_directories(p688_public_probe PRIVATE tests/support)
    target_link_libraries(p688_public_probe PRIVATE newlang_semantic newlang_parser)
    add_executable(p688_gate_test tests/p688/gate_test.c)
    target_include_directories(p688_gate_test PRIVATE tests/support)
    target_link_libraries(p688_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p688_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p688_c17_scalar_export.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p688/native.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p688_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p688")
    add_test(NAME p688_selected_call_oom.unit COMMAND p688_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p688/threshold.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p688/limit.nl")

    add_executable(p685_public_probe tests/p685/public_probe.c)
    target_include_directories(p685_public_probe PRIVATE tests/support)
    target_link_libraries(p685_public_probe PRIVATE newlang_semantic newlang_parser)
    add_executable(p685_gate_test tests/p685/gate_test.c)
    target_include_directories(p685_gate_test PRIVATE tests/support)
    target_link_libraries(p685_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p685_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p685_zero_formal_u8.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p685/native.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p685_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p685")
    add_test(NAME p685_shared_call_gate_oom.unit COMMAND p685_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p685/pump.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p685/sensor.nl")

    # P679: ordinary adopted source, no compiler/issuer changes.
    add_executable(p679_public_probe tests/p679/public_probe.c)
    target_include_directories(p679_public_probe PRIVATE tests/support)
    target_link_libraries(p679_public_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p679_device_settings_swap.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p679/native.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p679_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/examples/device_settings_swap.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p679/freeze.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p679/comparison.c17")
    add_test(NAME p679_invalid_source.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p679/negative.py" "$<TARGET_FILE:newlangc>")

    add_executable(p514_gate_test tests/p514/gate_test.c)
    target_link_libraries(p514_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p514_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    foreach(group poison oom)
        add_test(NAME p514_${group}.unit COMMAND p514_gate_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p514/compose_true.nl")
    endforeach()
    add_test(NAME p514_composition_native.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/legacy_loan_current.py" p514
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p514_public_probe>"
        "$<TARGET_FILE:p514_gate_test>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p514" "${NEWLANG_SANITIZER}")
    add_executable(p517_public_probe tests/p517/public_probe.c)
    target_link_libraries(p517_public_probe PRIVATE newlang_semantic)
    add_executable(p517_gate_test tests/p517/gate_test.c)
    target_link_libraries(p517_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p517_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    add_test(NAME p517_identity_poison.unit COMMAND p517_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p517/r516_true.nl")
    add_test(NAME p517_oom.unit COMMAND p514_gate_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p517/r516_true.nl")
    add_test(NAME p517_r516_composition_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p517/native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p517_public_probe>"
        "$<TARGET_FILE:p517_gate_test>" "$<TARGET_FILE:p514_gate_test>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p517" "${NEWLANG_SANITIZER}")
    add_executable(p521_owned_probe tests/p521/owned_probe.c)
    target_link_libraries(p521_owned_probe PRIVATE newlang_checked_c_node newlang_semantic)
    add_executable(p521_call_gate tests/p521/call_gate.c)
    target_link_libraries(p521_call_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p521_call_evidence.unit COMMAND p521_call_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p521/combined_true.nl")
    add_test(NAME p521_identity_poison.unit COMMAND p517_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p521/combined_true.nl")
    add_test(NAME p521_oom.unit COMMAND p514_gate_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p521/combined_true.nl")
    add_test(NAME p521_copy_call_composition_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p521/native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p521_owned_probe>"
        "$<TARGET_FILE:p517_public_probe>" "$<TARGET_FILE:p521_call_gate>"
        "$<TARGET_FILE:p514_gate_test>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p521" "${NEWLANG_SANITIZER}")
    add_executable(diagnostic_test tests/unit/diagnostic_test.c)
    target_link_libraries(diagnostic_test PRIVATE newlang_diagnostic)
    add_test(NAME diagnostics.unit COMMAND diagnostic_test)

    add_executable(source_test tests/unit/source_test.c)
    target_link_libraries(source_test PRIVATE newlang_source)
    # Linux-only fault injection in tests; no production allocator interface.
    target_link_options(source_test PRIVATE -Wl,--wrap=malloc)
    add_test(NAME source.unit COMMAND source_test)

    add_executable(lexer_test tests/unit/lexer_test.c)
    target_link_libraries(lexer_test PRIVATE newlang_lexer)
    add_test(NAME lexer.unit COMMAND lexer_test)

    add_executable(lexical_frontend_test tests/integration/lexical_frontend_test.c)
    target_link_libraries(lexical_frontend_test PRIVATE newlang_lexer)
    target_link_options(lexical_frontend_test PRIVATE -Wl,--wrap=realloc)
    add_test(NAME source_lexer.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/lexical_frontend_test.py"
        "$<TARGET_FILE:lexical_frontend_test>")

    add_executable(parser_test tests/unit/parser_test.c)
    target_link_libraries(parser_test PRIVATE newlang_parser)
    target_link_options(parser_test PRIVATE -Wl,--wrap=malloc)
    foreach(group type expression loan ownership limits diagnostics)
        add_test(NAME parser_${group}.unit COMMAND parser_test ${group})
    endforeach()
    add_executable(syntax_frontend_test tests/integration/syntax_frontend_test.c)
    target_link_libraries(syntax_frontend_test PRIVATE newlang_parser)
    add_test(NAME source_parser.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/syntax_frontend_test.py"
        "$<TARGET_FILE:syntax_frontend_test>")

    add_executable(semantic_test tests/unit/semantic_test.c)
    target_link_libraries(semantic_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(semantic_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group type value_use domain transition loan failure)
        add_test(NAME semantic_${group}.unit COMMAND semantic_test ${group})
    endforeach()
    add_executable(p2476_references_test tests/p2476/references/test.c)
    target_link_libraries(p2476_references_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2476_references.unit COMMAND p2476_references_test)
    add_executable(semantic_frontend_test tests/integration/semantic_frontend_test.c)
    target_link_libraries(semantic_frontend_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME source_semantic.integration COMMAND semantic_frontend_test)

    add_executable(p2567_frozen_test tests/p2567/frozen_test.c)
    target_link_libraries(p2567_frozen_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(p2567_frozen_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc
        -Wl,--wrap=realloc -Wl,--wrap=free)
    add_test(NAME p2567_frozen.unit COMMAND p2567_frozen_test)

    add_executable(raw_storage_test tests/unit/raw_storage_test.c)
    target_link_libraries(raw_storage_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(raw_storage_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group claim byte copy access current failure limit diagnostic reborrow partition)
        add_test(NAME raw_${group}.unit COMMAND raw_storage_test ${group})
    endforeach()
    add_executable(raw_storage_cycle_test tests/integration/raw_storage_cycle_test.c)
    target_link_libraries(raw_storage_cycle_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME raw_storage_cycle.integration COMMAND raw_storage_cycle_test)

    add_executable(source_slice_test tests/unit/source_slice_test.c)
    target_link_libraries(source_slice_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(source_slice_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser binding receiving aggregate failure diagnostic integer_conversion bool_literal)
        add_test(NAME p5_${group}.unit COMMAND source_slice_test ${group})
    endforeach()

    add_executable(source_slice_frontend_test tests/integration/source_slice_frontend_test.c)
    target_link_libraries(source_slice_frontend_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p5_source_checked.integration COMMAND source_slice_frontend_test)

    add_executable(sum_slice_test tests/unit/sum_slice_test.c)
    target_link_libraries(sum_slice_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(sum_slice_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser registry consuming borrowed storage lifetime failure)
        add_test(NAME p6_${group}.unit COMMAND sum_slice_test ${group})
    endforeach()

    add_executable(sum_frontend_test tests/integration/sum_frontend_test.c)
    target_link_libraries(sum_frontend_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p6_source_checked.integration COMMAND sum_frontend_test)

    add_executable(ref_join_test tests/unit/ref_join_test.c)
    target_link_libraries(ref_join_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(ref_join_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group lifecycle boundary invalid identity failure)
        add_test(NAME p7_${group}.unit COMMAND ref_join_test ${group})
    endforeach()

    add_executable(ref_join_frontend_test tests/integration/ref_join_frontend_test.c)
    target_link_libraries(ref_join_frontend_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p7_source_checked.integration COMMAND ref_join_frontend_test)

    add_executable(function_body_test tests/unit/function_body_test.c)
    target_link_libraries(function_body_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(function_body_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group registration exit ownership failure)
        add_test(NAME p8_${group}.unit COMMAND function_body_test ${group})
    endforeach()

    add_executable(function_body_frontend_test tests/integration/function_body_frontend_test.c)
    target_link_libraries(function_body_frontend_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p8_source_checked.integration COMMAND function_body_frontend_test)

    add_executable(return_test tests/unit/return_test.c)
    target_link_libraries(return_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(return_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group syntax transfer exit failure effects availability)
        add_test(NAME p9_${group}.unit COMMAND return_test ${group})
    endforeach()
    add_test(NAME p9_decoder.integration COMMAND return_test workload)

    add_executable(function_source_test tests/unit/function_source_test.c)
    target_link_libraries(function_source_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(function_source_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group grammar names visibility precision behavior failure limits)
        add_test(NAME p11_${group}.unit COMMAND function_source_test ${group})
    endforeach()

    add_executable(structural_name_test tests/unit/structural_name_test.c)
    target_link_libraries(structural_name_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(structural_name_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group ingress header member failure)
        add_test(NAME p12_${group}.unit COMMAND structural_name_test ${group})
    endforeach()

    add_executable(control_test tests/unit/control_test.c)
    target_link_libraries(control_test PRIVATE newlang_semantic)
    target_link_options(control_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group exits header origins failure integration)
        add_test(NAME p14_pre_${group}.unit COMMAND control_test ${group})
    endforeach()

    add_executable(loop_test tests/unit/loop_test.c)
    target_link_libraries(loop_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(loop_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(workload RANGE 1 40)
        add_test(NAME p14_w${workload}.unit COMMAND loop_test ${workload})
    endforeach()
    add_test(NAME m1085_source_break_provenance.unit COMMAND loop_test 41)

    foreach(probe provenance_test oom_probe break_add_oom)
        add_executable(p1088_${probe} tests/p1088/${probe}.c)
        target_link_libraries(p1088_${probe} PRIVATE newlang_semantic newlang_parser)
        target_link_options(p1088_${probe} PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
        add_test(NAME p1088_${probe}.unit COMMAND p1088_${probe})
    endforeach()

    add_executable(if_test tests/unit/if_test.c)
    target_link_libraries(if_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(if_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group grammar bool flow identity ref effects nested failure limits)
        add_test(NAME p13_${group}.unit COMMAND if_test ${group})
    endforeach()

    add_executable(unit_name_test tests/unit/unit_name_test.c)
    target_link_libraries(unit_name_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(unit_name_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group admission builtin failure)
        add_test(NAME p10_${group}.unit COMMAND unit_name_test ${group})
    endforeach()

    add_executable(argument_compatibility_test tests/unit/argument_compatibility_test.c)
    target_link_libraries(argument_compatibility_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME r4_01_argument_compatibility.unit COMMAND argument_compatibility_test)

    if(NOT NEWLANG_FRONTEND_ONLY)
        add_executable(llvm_smoke tests/integration/llvm_smoke.c)
        target_link_libraries(llvm_smoke PRIVATE newlang_options newlang_llvm)
        set_target_properties(llvm_smoke PROPERTIES LINKER_LANGUAGE CXX)
        add_test(NAME llvm.c_api COMMAND llvm_smoke)
    endif()
    add_test(NAME cli.check_source COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/check_cli_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME frontend_build_policy.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/frontend_build_policy_test.py"
        "${CMAKE_COMMAND}" "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_C_COMPILER}")

    foreach(case version help no_arguments invalid_option extra_argument)
        add_test(NAME cli.${case} COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/cli_test.py"
            "$<TARGET_FILE:newlangc>" "${case}")
    endforeach()
    add_executable(local_root_test tests/unit/local_root_test.c)
    target_link_libraries(local_root_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(local_root_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser evidence direct_write_root mutation negatives conflict resource failures)
        add_test(NAME local_root_${group}.unit COMMAND local_root_test ${group})
    endforeach()
    add_test(NAME local_root_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/checked_c_local_root_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1875_local_addr.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1875/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1875/addr.nl")
    add_test(NAME p1878_address_data.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1878/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2073_usize_comparisons.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2073/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2143_if_comparison.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2077/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1882_explicit_numeric.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1882/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1885_byte_codec.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1885/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1890_runtime_conversion.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1890/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1897_direct_widening.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1897/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1900_direct_unit_copy.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1900/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1907_caller_widening_comparison.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1907/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1914_guarded_narrow_copy.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1914/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1923_caller_comparison_if.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1923/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p1931_caller_local_widening_if.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1931/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1933_caller_if_unit_copy.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1933/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" --local)
    add_test(NAME p1940_caller_if_scalar_copy.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1940/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1945_two_widening_if.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1945/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1951_selected_byte_helper.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1951/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1957_guarded_record_byte.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1957/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1957_direct_count.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1957/direct_count.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1961_computed_byte_readonly.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1961/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1965_computed_byte_writer.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1965/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1983_post_loan_readonly.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1983/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2007_post_loan_readonly_result_use.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2007/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2011_composed_post_loan_readonly_result_use.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2011/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2014_selected_readonly_consumer.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2014/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2015_displaced_readonly_report.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2015/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2019_retained_report.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2019/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2029_post_write_octet.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2029/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2032_registered_writer_octet.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2032/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2038_decoded_readonly_forwarding.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2038/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2067_ordinary_bool_result.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2067/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2071_bool_call_conditional.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2071/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1968_guarded_narrowing_span.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1968/run.py" "$<TARGET_FILE:newlangc>")
    add_test(NAME p1970_direct_count_writer.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1970/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1975_named_computed_writer.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1975/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1984_callee_field_copy.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1984/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1993_readonly_field_forwarding.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1993/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1997_typed_readonly_consumers.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1997/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2021_live_octet_field_copy.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2021/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2026_direct_octet_operands.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2026/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2003_post_loan_writer_profiles.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2003/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p866_public tests/p866/public.c)
    add_executable(p866_integrity tests/p866/integrity.c)
    add_executable(p866_oom tests/p866/oom.c)
    foreach(target p866_public p866_integrity p866_oom)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser)
    endforeach()
    target_link_options(p866_oom PRIVATE -Wl,--wrap=calloc)
    add_test(NAME p866_equality_public.unit COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/cli.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p866_public>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866" public)
    add_test(NAME p866_prefix_integrity.unit COMMAND p866_integrity
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/trim_true.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/fan_false.nl")
    add_test(NAME p866_reached_validator_oom.unit COMMAND p866_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/trim_false.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/fan_true.nl")
    add_test(NAME p866_source_cli.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/cli.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p866_public>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866" native)
    add_executable(p878_guard tests/p878/guard.c)
    target_link_libraries(p878_guard PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    add_test(NAME p878_unit_binding_public.unit COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/cli.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p866_public>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878" public)
    add_test(NAME p878_backend_guards.unit COMMAND p878_guard
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/relay_equal_binding.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/audio_unequal_binding.nl")
    add_test(NAME p878_prefix_integrity.unit COMMAND p866_integrity
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/relay_equal_binding.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/audio_unequal_binding.nl")
    add_test(NAME p878_reached_prefix_oom.unit COMMAND p866_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/relay_unequal_binding.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/audio_equal_binding.nl")
    add_test(NAME p878_source_cli.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/cli.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p866_public>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878" native)
    add_executable(p817_public tests/p817/public.c)
    add_executable(p817_integrity tests/p817/integrity.c)
    add_executable(p817_oom tests/p817/oom.c)
    foreach(target p817_public p817_integrity p817_oom)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_link_options(p817_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=nl_copy_body_seal_calls)
    add_test(NAME p817_pump_public.unit COMMAND p817_public
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/pump_true.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/pump_false.nl" 0)
    add_test(NAME p817_charge_public.unit COMMAND p817_public
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/charge_true.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/charge_false.nl" 1)
    add_test(NAME p817_arm_integrity.unit COMMAND p817_integrity
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/charge_false.nl")
    add_test(NAME p817_issuer_oom.unit COMMAND p817_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/pump_false.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/charge_false.nl")
    add_test(NAME p817_cli_boundaries.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p817/cli.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}" trial9 "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p790_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p790/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p778_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p790")
    add_test(NAME p790_arm_integrity.unit COMMAND p785_integrity
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p790/sources/meter.nl")
    add_test(NAME p790_arm_oom.unit COMMAND p785_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p790/sources/valve.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p790/sources/meter.nl")
    add_test(NAME p790_driver_oom.unit COMMAND p774_driver_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p790/sources/meter.nl")
    add_executable(p785_public tests/p785/public.c)
    add_executable(p785_integrity tests/p785/integrity.c)
    add_executable(p785_oom tests/p785/oom.c)
    foreach(target p785_public p785_integrity p785_oom)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_link_options(p785_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=nl_copy_body_seal_calls)
    add_test(NAME p785_r_b_public.unit COMMAND p785_public
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p778/external_r776/positive_t_interposed.nl" 1)
    add_test(NAME p785_pressure_arm_public.unit COMMAND p785_public
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p785/sources/pressure_arm.nl" 2)
    add_test(NAME p785_arm_integrity.unit COMMAND p785_integrity
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p785/sources/pressure_arm.nl")
    add_test(NAME p785_issuer_oom.unit COMMAND p785_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p778/external_r776/positive_t_interposed.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p785/sources/pressure_arm.nl")
    add_test(NAME p785_cli_boundaries.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p785/cli.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p785")
    add_executable(p965_ownership tests/p965/ownership.c)
    target_include_directories(p965_ownership PRIVATE tests/support)
    target_link_libraries(p965_ownership PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p965_ownership PRIVATE -Wl,--wrap=free)
    add_executable(p965_oom tests/p965/oom.c)
    target_include_directories(p965_oom PRIVATE tests/support)
    target_link_libraries(p965_oom PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p965_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=nl_h_custody_attach -Wl,--wrap=nl_h_custody_reserve)
    foreach(source echo window t_only plain loop continuation four_field lexical)
        set(p965_backend node)
        if(source STREQUAL "t_only" OR source STREQUAL "plain" OR source STREQUAL "loop")
            set(p965_backend scalar)
        endif()
        add_test(NAME p965_${source}_ownership.unit COMMAND p965_ownership
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/${source}.nl" "${p965_backend}")
        add_test(NAME p965_${source}_oom.unit COMMAND p965_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/${source}.nl" CHECK "${p965_backend}")
        add_test(NAME p965_${source}_definition_oom.unit COMMAND p965_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/${source}.nl" definition "${p965_backend}")
    endforeach()
    add_executable(p965_output tests/p965/output.c)
    target_include_directories(p965_output PRIVATE tests/support)
    target_link_libraries(p965_output PRIVATE newlang_semantic newlang_parser newlang_checked_c_node newlang_diagnostic)
    target_link_options(p965_output PRIVATE -Wl,--wrap=nl_checked_c_node)
    add_test(NAME p965_named_if.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/output.py" "$<TARGET_FILE:p965_output>" "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/window.nl")
    add_executable(p965_c89_guard tests/p965/c89/guard.c)
    target_include_directories(p965_c89_guard PRIVATE tests/support)
    target_link_libraries(p965_c89_guard PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p965_c89_guard PRIVATE -Wl,--wrap=nl_h_custody_reserve -Wl,--wrap=nl_h_custody_commit -Wl,--wrap=nl_checked_destroy)
    add_test(NAME p965_c89_guard_charge.unit COMMAND p965_c89_guard
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/charge_false.nl" u8)
    add_test(NAME p965_c89_guard_trim.unit COMMAND p965_c89_guard
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/trim_true.nl" unit)
    add_test(NAME p965_c89_guard_fan.unit COMMAND p965_c89_guard
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/fan_false.nl" unit)
    add_test(NAME p965_c89_guard_relay.unit COMMAND p965_c89_guard
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/relay_equal_binding.nl" unit)
    add_executable(p965_c89_observer tests/p965/c89/observer.c)
    target_include_directories(p965_c89_observer PRIVATE tests/support)
    target_link_libraries(p965_c89_observer PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p965_c89_observer PRIVATE -Wl,--wrap=nl_h_custody_reserve -Wl,--wrap=nl_h_custody_commit -Wl,--wrap=nl_checked_destroy)
    add_test(NAME p965_c89_observe_charge.unit COMMAND p965_c89_observer
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/charge_false.nl" u8)
    add_test(NAME p965_c89_observe_trim.unit COMMAND p965_c89_observer
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/trim_true.nl" unit)
    add_test(NAME p965_c89_observe_fan.unit COMMAND p965_c89_observer
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p866/sources/fan_false.nl" unit)
    add_test(NAME p965_c89_observe_relay.unit COMMAND p965_c89_observer
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p878/sources/relay_equal_binding.nl" unit)
    add_executable(p965_c89_entry_source tests/p965/c89/entry_source.c)
    target_include_directories(p965_c89_entry_source PRIVATE tests/support)
    target_link_libraries(p965_c89_entry_source PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    foreach(source echo window)
        add_test(NAME p965_c89_entry_${source}.unit COMMAND p965_c89_entry_source
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/${source}.nl")
    endforeach()
    add_executable(p974_entry_auth tests/p974/entry.c)
    target_include_directories(p974_entry_auth PRIVATE tests/support)
    target_link_libraries(p974_entry_auth PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    add_executable(p974_driver tests/p974/driver.c)
    target_include_directories(p974_driver PRIVATE tests/support)
    target_link_libraries(p974_driver PRIVATE newlang_semantic newlang_parser newlang_checked_c_node newlang_diagnostic)
    target_link_options(p974_driver PRIVATE -Wl,--wrap=nl_semantic_check_expression -Wl,--wrap=nl_checked_destroy)
    foreach(profile charge trim fan relay)
        if(profile STREQUAL "charge")
            set(p974_source "tests/p813/sources/charge_false.nl")
            set(p974_kind u8)
        elseif(profile STREQUAL "trim")
            set(p974_source "tests/p866/sources/trim_true.nl")
            set(p974_kind unit)
        elseif(profile STREQUAL "fan")
            set(p974_source "tests/p866/sources/fan_false.nl")
            set(p974_kind unit)
        else()
            set(p974_source "tests/p878/sources/relay_equal_binding.nl")
            set(p974_kind unit)
        endif()
        add_test(NAME p974_${profile}_entry.unit COMMAND p974_entry_auth
            "${CMAKE_CURRENT_SOURCE_DIR}/${p974_source}" "${p974_kind}")
        add_test(NAME p974_${profile}_v0.unit COMMAND p974_driver probe
            "${CMAKE_CURRENT_SOURCE_DIR}/${p974_source}" "${p974_kind}")
    endforeach()
    add_test(NAME p974_named_charge_precision.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/named_invalid.py" "$<TARGET_FILE:p974_driver>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p813/sources/charge_false.nl" 0)
    add_test(NAME p974_named_v0_valid.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/named_invalid.py" "$<TARGET_FILE:p974_driver>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/same_value_local.nl" 0)
    add_test(NAME p2140_incomplete_call_context.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/named_invalid.py" "$<TARGET_FILE:p974_driver>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2140/composed.nl" 0)
    add_test(NAME p2143_incomplete_call_context.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/named_invalid.py" "$<TARGET_FILE:p974_driver>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2143/byte-actual.nl" 0)
    add_executable(p982_probe tests/p982/probe.c)
    target_include_directories(p982_probe PRIVATE tests/support)
    target_link_libraries(p982_probe PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    add_executable(p982_oom tests/p982/oom.c)
    target_include_directories(p982_oom PRIVATE tests/support)
    target_link_libraries(p982_oom PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p982_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    foreach(p982_source after_true after_false second_true second_false)
        add_test(NAME p982_${p982_source}_auth.unit COMMAND p982_probe
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p982/sources/${p982_source}.nl")
        add_test(NAME p982_${p982_source}_oom.unit COMMAND p982_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p982/sources/${p982_source}.nl")
    endforeach()
    add_test(NAME p982_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p982/run.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p982")
    add_executable(p990_probe tests/p990/probe.c)
    target_include_directories(p990_probe PRIVATE tests/support)
    target_link_libraries(p990_probe PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    add_executable(p990_oom tests/p990/oom.c)
    target_include_directories(p990_oom PRIVATE tests/support)
    target_link_libraries(p990_oom PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p990_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p990_before_direct_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/before_direct.nl" "1" "1" "121")
    add_test(NAME p990_before_direct_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/before_direct.nl")
    add_test(NAME p990_after_true_direct_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_true_direct.nl" "1" "1" "151")
    add_test(NAME p990_after_true_direct_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_true_direct.nl")
    add_test(NAME p990_after_false_direct_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_false_direct.nl" "1" "1" "151")
    add_test(NAME p990_after_false_direct_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_false_direct.nl")
    add_test(NAME p990_before_bound_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/before_bound.nl" "0" "1" "121")
    add_test(NAME p990_before_bound_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/before_bound.nl")
    add_test(NAME p990_after_true_bound_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_true_bound.nl" "0" "1" "151")
    add_test(NAME p990_after_true_bound_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_true_bound.nl")
    add_test(NAME p990_after_false_bound_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_false_bound.nl" "0" "1" "151")
    add_test(NAME p990_after_false_bound_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/after_false_bound.nl")
    add_test(NAME p990_p986_t_only_direct_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_only_direct.nl" "1" "0" "107")
    add_test(NAME p990_p986_t_only_bound_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_only_bound.nl" "0" "0" "107")
    add_test(NAME p990_p986_t_before_allocation_direct_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_allocation_direct.nl" "1" "1" "107")
    add_test(NAME p990_p986_t_before_allocation_direct_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_allocation_direct.nl")
    add_test(NAME p990_p986_t_before_allocation_bound_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_allocation_bound.nl" "0" "1" "107")
    add_test(NAME p990_p986_t_before_allocation_bound_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_allocation_bound.nl")
    add_test(NAME p990_p986_t_before_h_read_direct_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_h_read_direct.nl" "1" "1" "107")
    add_test(NAME p990_p986_t_before_h_read_direct_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_h_read_direct.nl")
    add_test(NAME p990_p986_t_before_h_read_bound_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_h_read_bound.nl" "0" "1" "107")
    add_test(NAME p990_p986_t_before_h_read_bound_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/p986/t_before_h_read_bound.nl")
    add_test(NAME p990_unreachable_direct_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/negative_duplicate_return.nl" "1" "1" "121")
    add_test(NAME p990_unreachable_direct_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/negative_duplicate_return.nl")
    add_test(NAME p990_unreachable_bound_auth.unit COMMAND p990_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/calibration_unreachable_bound_v2.nl" "0" "1" "121")
    add_test(NAME p990_unreachable_bound_oom.unit COMMAND p990_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/sources/calibration_unreachable_bound_v2.nl")
    add_test(NAME p990_new_native.integration COMMAND "${Python3_EXECUTABLE}"
        -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2177/p990_current.py" "${NEWLANG_BEFORE_GCC_GUARD}"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p990_p986_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/run.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990" "p986")
    add_test(NAME p990_negative_sources.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990/run.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p990" "negative")
    add_executable(p1107_probe tests/p1107/probe.c)
    newlang_add_registration_oom(p1107_oom p1107/probe.c reached)
    target_compile_definitions(p1107_oom PRIVATE P1107_OOM)
    foreach(target p1107_probe p1107_oom)
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic newlang_parser)
    endforeach()
    target_link_options(p1107_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc
        -Wl,--wrap=calloc -no-pie
        -Wl,--wrap=nl_parser_parse_function_unit -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    target_compile_options(p1107_oom PRIVATE -fno-pie)
    foreach(profile 01-bound 02-inline 03-no-caller-write 04-two-originals 05-equal-bits-old)
        if(profile STREQUAL "02-inline")
            set(p1107_args 0 153 203)
        elseif(profile STREQUAL "03-no-caller-write")
            set(p1107_args 1 214 91)
        elseif(profile STREQUAL "04-two-originals")
            set(p1107_args 0 205 139)
        elseif(profile STREQUAL "05-equal-bits-old")
            set(p1107_args 1 185 185)
        else()
            set(p1107_args 1 185 226)
        endif()
        add_test(NAME p1107_${profile}.unit COMMAND p1107_probe
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1107/sources/${profile}.nl" ${p1107_args})
    endforeach()
    add_test(NAME p1107_outside_current.unit COMMAND p1107_probe --outside
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1107/sources/06-outside-control.nl")
    add_test(NAME p1107_bound_oom.unit COMMAND p1107_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1107/sources/01-bound.nl" 1 185 226)
    add_test(NAME p1107_inline_oom.unit COMMAND p1107_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1107/sources/02-inline.nl" 0 153 203)
    add_test(NAME p1107_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1107/run.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" candidate)
    add_executable(p1117_probe tests/p1117/probe.c)
    add_executable(p1117_lineage tests/p1117/lineage_v2.c)
    add_executable(p1117_safety tests/p1117/safety_v3.c)
    newlang_add_registration_oom(p1117_oom p1117/safety_oom_v2.c fault_reached)
    foreach(target p1117_probe p1117_lineage p1117_safety p1117_oom)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic)
        target_compile_options(${target} PRIVATE -UNDEBUG)
    endforeach()
    target_link_options(p1117_probe PRIVATE -Wl,--wrap=nl_if_field_prepare)
    add_test(NAME p1117_actual_return_lineage.unit COMMAND p1117_lineage
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/sources/01-equality.nl")
    target_compile_definitions(p1117_oom PRIVATE P1117_OOM)
    target_link_options(p1117_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc
        -Wl,--wrap=realloc -no-pie)
    target_compile_options(p1117_oom PRIVATE -fno-pie)
    target_link_options(p1117_oom PRIVATE -Wl,--wrap=nl_parser_parse_function_unit
        -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    foreach(profile 01-equality 02-less-than 09-wide-equality)
        add_test(NAME p1117_${profile}_current.unit COMMAND p1117_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-equality 02-less-than)
        add_test(NAME p1117_${profile}_oom.unit COMMAND p1117_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/sources/${profile}.nl")
        set_tests_properties(p1117_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME p1117_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/current_native.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p1117_probe>"
        "${CMAKE_CURRENT_BINARY_DIR}/p1117-native"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p1117_c217_lineage tests/p1117/c217/probe.c)
    target_include_directories(p1117_c217_lineage PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(p1117_c217_lineage PRIVATE
        newlang_checked_c_node newlang_semantic)
    target_compile_options(p1117_c217_lineage PRIVATE -UNDEBUG)
    foreach(profile 01-return-alias 02-tail-alias 03-return-if 04-tail-if)
        string(REGEX REPLACE "^[0-9]+-" "" p1117_c217_shape "${profile}")
        add_test(NAME p1117_c217_${profile}_lineage.unit
            COMMAND p1117_c217_lineage repair
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/c217/sources/${profile}.nl"
            "${p1117_c217_shape}")
    endforeach()
    foreach(profile 01-return-alias 02-tail-alias)
        add_test(NAME p1117_c217_${profile}_oom.unit COMMAND p1117_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/c217/sources/${profile}.nl")
        set_tests_properties(p1117_c217_${profile}_oom.unit PROPERTIES
            RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME p1117_c217_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/c217/run.py" repair
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p1117_c217_lineage>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1117/c217"
        "${CMAKE_CURRENT_BINARY_DIR}/p1117-c217-native"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}")
    add_executable(p1123_safety tests/p1123/safety.c)
    newlang_add_registration_oom(p1123_oom p1123/safety.c hit)
    foreach(target p1123_safety p1123_oom)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic)
        target_compile_options(${target} PRIVATE -UNDEBUG)
    endforeach()
    target_compile_definitions(p1123_oom PRIVATE P1123_OOM)
    target_compile_options(p1123_oom PRIVATE -fno-pie)
    target_link_options(p1123_oom PRIVATE -no-pie -Wl,--wrap=malloc
        -Wl,--wrap=calloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_parser_parse_function_unit
        -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    foreach(profile 01-stutter-less 02-stutter-equality 11-prefix-current
                    13-reversed-arms 14-first-break)
        add_test(NAME p1123_${profile}_current.unit COMMAND p1123_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1123/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-stutter-less 02-stutter-equality 11-prefix-current)
        add_test(NAME p1123_${profile}_oom.unit COMMAND p1123_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1123/sources/${profile}.nl")
        set_tests_properties(p1123_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME p1123_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1123/current.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1123_safety>"
        "${CMAKE_CURRENT_BINARY_DIR}/p1123-native"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p1133_safety tests/p1133/safety.c)
    newlang_add_registration_oom(p1133_oom p1133/safety.c hit)
    foreach(target p1133_safety p1133_oom)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic)
        target_compile_options(${target} PRIVATE -UNDEBUG)
    endforeach()
    target_compile_definitions(p1133_oom PRIVATE P1133_OOM)
    target_compile_options(p1133_oom PRIVATE -fno-pie)
    target_link_options(p1133_oom PRIVATE -no-pie -Wl,--wrap=malloc
        -Wl,--wrap=calloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_parser_parse_function_unit
        -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    foreach(profile 01-add-three 02-sub-three)
        add_test(NAME p1133_${profile}_current.unit COMMAND p1133_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1133/sources/${profile}.nl")
        add_test(NAME p1133_${profile}_oom.unit COMMAND p1133_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1133/sources/${profile}.nl")
        set_tests_properties(p1133_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME p1133_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1133/run.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1133_safety>"
        "${CMAKE_CURRENT_BINARY_DIR}/p1133-native"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p1133_guard_bounds.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1133/bounds/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1133-bounds")
    add_executable(p1139_safety tests/p1139/safety.c)
    newlang_add_registration_oom(p1139_oom p1139/safety.c hit)
    foreach(target p1139_safety p1139_oom)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic)
        target_compile_options(${target} PRIVATE -UNDEBUG)
    endforeach()
    target_compile_definitions(p1139_oom PRIVATE P1139_OOM)
    target_compile_options(p1139_oom PRIVATE -fno-pie)
    target_link_options(p1139_oom PRIVATE -no-pie -Wl,--wrap=malloc
        -Wl,--wrap=calloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_parser_parse_function_unit
        -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    foreach(profile 01-add-many 05-sub-many)
        add_test(NAME p1139_${profile}_current.unit COMMAND p1139_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1139/sources/${profile}.nl")
        add_test(NAME p1139_${profile}_oom.unit COMMAND p1139_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1139/sources/${profile}.nl")
        set_tests_properties(p1139_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME p1139_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1139/run.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p1139_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1139-native")
    add_executable(p1146_safety tests/p1146/safety.c)
    newlang_add_registration_oom(p1146_oom p1146/safety.c hit)
    foreach(target p1146_safety p1146_oom)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic)
        target_compile_options(${target} PRIVATE -UNDEBUG)
    endforeach()
    target_compile_definitions(p1146_oom PRIVATE P1146_OOM)
    target_compile_options(p1146_oom PRIVATE -fno-pie)
    target_link_options(p1146_oom PRIVATE -no-pie -Wl,--wrap=malloc
        -Wl,--wrap=calloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_parser_parse_function_unit
        -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    foreach(profile 01-add-many-first 02-add-zero-second 03-sub-many-second 04-add-one-first)
        add_test(NAME p1146_${profile}_current.unit COMMAND p1146_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1146/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-add-many-first 03-sub-many-second)
        add_test(NAME p1146_${profile}_oom.unit COMMAND p1146_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1146/sources/${profile}.nl")
        set_tests_properties(p1146_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    add_test(NAME p1146_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1146/native_current.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1146_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1146-native" "$<TARGET_FILE:p2227_observe>")
    add_executable(p1176_safety tests/p1176/safety.c)
    add_executable(p1176_oom tests/p1176/safety.c)
    add_executable(p1176_census tests/p1176/census.c)
    foreach(target p1176_safety p1176_oom p1176_census)
        target_include_directories(${target} PRIVATE src)
        target_compile_options(${target} PRIVATE -UNDEBUG)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_compile_definitions(p1176_oom PRIVATE P1176_OOM)
    target_compile_options(p1176_oom PRIVATE -fno-pie)
    target_link_options(p1176_oom PRIVATE -no-pie -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    target_link_options(p1176_census PRIVATE -Wl,--wrap=nl_sem_clone
        -Wl,--wrap=nl_semantic_create -Wl,--wrap=nl_semantic_destroy
        -Wl,--wrap=nl_sem_commit)
    foreach(profile 01-phase-left 02-phase-right 03-one-edge 04-zero-edge 05-phase-equality 06-incoming-alias)
        add_test(NAME p1176_${profile}_current.unit COMMAND p1176_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1176/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-phase-left 06-incoming-alias)
        add_test(NAME p1176_${profile}_oom.unit COMMAND p1176_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1176/sources/${profile}.nl")
        set_tests_properties(p1176_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    foreach(profile 01-phase-left 80-literal-control)
        add_test(NAME p1176_${profile}_census.unit COMMAND p1176_census
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1176/sources/${profile}.nl")
    endforeach()
    add_test(NAME p1176_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1176/run.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1176_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
        "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_BINARY_DIR}/p1176-native")
    add_executable(p1184_safety tests/p1184/safety.c)
    add_executable(p1184_oom tests/p1184/safety.c)
    add_executable(p1184_census tests/p1184/census.c)
    add_executable(p1184_signature tests/p1184/c246a/signature.c tests/p1184/c246a/signature_driver.c)
    target_include_directories(p1184_signature PRIVATE src)
    target_compile_options(p1184_signature PRIVATE -UNDEBUG)
    target_link_libraries(p1184_signature PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    foreach(profile 01-helper-loop 06-after-main-alias)
        add_test(NAME p1184_${profile}_signature_origin.unit COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/signature_forward.py"
            "$<TARGET_FILE:p1184_signature>" "tests/p1184/sources/${profile}.nl")
    endforeach()
    foreach(target p1184_safety p1184_oom p1184_census)
        target_include_directories(${target} PRIVATE src)
        target_compile_options(${target} PRIVATE -UNDEBUG)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_compile_definitions(p1184_oom PRIVATE P1184_OOM)
    target_compile_options(p1184_oom PRIVATE -fno-pie)
    target_link_options(p1184_oom PRIVATE -no-pie -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    target_link_options(p1184_census PRIVATE -Wl,--wrap=nl_sem_clone
        -Wl,--wrap=nl_semantic_create -Wl,--wrap=nl_semantic_destroy
        -Wl,--wrap=nl_sem_commit)
    foreach(profile 01-helper-loop 02-helper-alias-loop 03-one-edge 04-zero-edge 05-same-bits 06-after-main-alias)
        add_test(NAME p1184_${profile}_current.unit COMMAND p1184_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1184/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-helper-loop 06-after-main-alias)
        add_test(NAME p1184_${profile}_oom.unit COMMAND p1184_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1184/sources/${profile}.nl")
        set_tests_properties(p1184_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    foreach(profile 01-helper-loop 80-inline-control)
        add_test(NAME p1184_${profile}_census.unit COMMAND p1184_census
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1184/sources/${profile}.nl")
    endforeach()
    add_test(NAME p1184_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1184/run.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1184_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
        "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_BINARY_DIR}/p1184-native")

    # C247 reuses the unchanged P-owned destruction/OOM/census machinery.
    execute_process(COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/equipment.py"
        "${CMAKE_CURRENT_BINARY_DIR}/p1188_predecessor_safety.h"
        COMMAND_ERROR_IS_FATAL ANY)
    add_executable(p1188_safety tests/p1188/safety-v2.c)
    add_executable(p1188_oom tests/p1184/safety.c)
    add_executable(p1188_census tests/p1184/census.c)
    foreach(target p1188_safety p1188_oom p1188_census)
        target_include_directories(${target} PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}")
        target_compile_options(${target} PRIVATE -UNDEBUG)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_compile_definitions(p1188_oom PRIVATE P1184_OOM)
    target_compile_options(p1188_oom PRIVATE -fno-pie)
    target_link_options(p1188_oom PRIVATE -no-pie -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    target_link_options(p1188_census PRIVATE -Wl,--wrap=nl_sem_clone
        -Wl,--wrap=nl_semantic_create -Wl,--wrap=nl_semantic_destroy
        -Wl,--wrap=nl_sem_commit)
    foreach(profile 01-init-one 02-actual-one 03-formal-one 04-all-one 05-all-two 06-eq-two)
        add_test(NAME p1188_${profile}_current.unit COMMAND p1188_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/sources/${profile}.nl")
    endforeach()
    foreach(profile 04-all-one 05-all-two)
        add_test(NAME p1188_${profile}_oom.unit COMMAND p1188_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/sources/${profile}.nl")
        set_tests_properties(p1188_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    add_test(NAME p1188_all_two_census.unit COMMAND p1188_census
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/sources/05-all-two.nl")
    add_test(NAME p1188_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/native-v3.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1188_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
        "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_BINARY_DIR}/p1188-native")
    add_executable(p1188_c250a_probe tests/p1188/c250a/probe.c)
    target_include_directories(p1188_c250a_probe PRIVATE src)
    target_compile_options(p1188_c250a_probe PRIVATE -UNDEBUG)
    target_link_libraries(p1188_c250a_probe PRIVATE
        newlang_semantic newlang_parser newlang_checked_c_node)
    add_test(NAME p1188_c250a_discard.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/c250a/run.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1188_c250a_probe>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
        "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_BINARY_DIR}/p1188-c250a")

    # C254 authenticates inherited old Copy values through the existing
    # entry/header/source custody; the original T/current consumer is reused.
    foreach(target p1188_c254_probe p1188_c254_capture)
        if(target STREQUAL "p1188_c254_probe")
            set(c254_source tests/p1188/c254/probe.c)
        else()
            set(c254_source tests/p1188/c254/capture.c)
        endif()
        add_executable(${target} ${c254_source})
        target_include_directories(${target} PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}")
        target_compile_options(${target} PRIVATE -UNDEBUG)
        target_link_libraries(${target} PRIVATE
            newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    foreach(profile 01-field-before-after 02-field-deep-quantity 03-literal-shadow)
        add_test(NAME p1188_c254_${profile}_capture.unit COMMAND p1188_c254_capture
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/c254/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-field-before-after 02-field-deep-quantity)
        add_test(NAME p1188_c254_${profile}_oom.unit COMMAND p1188_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/c254/sources/${profile}.nl")
        set_tests_properties(p1188_c254_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    foreach(profile 01-field-before-after 02-field-deep-quantity 06-prefix-retention-control)
        add_test(NAME p1188_c254_${profile}_census.unit COMMAND p1188_census
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/c254/sources/${profile}.nl")
    endforeach()
    add_test(NAME p1188_c254_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1188/c254/native-current.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1188_c254_probe>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
        "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_BINARY_DIR}/p1188-c254-native")

    include(tests/p1203/CMakeLists.txt)

    # Finite ordinary callee RETURNs feed the already authenticated loop
    # writer. Historical phase1 apparatus is immutable evidence; these are
    # its formatted live successors. No public issuer is added.
    foreach(target p1193_roles p1193_challenges p1193_census p1193_observe)
        if(target STREQUAL "p1193_roles")
            set(p1193_source tests/p1193/production/roles.c)
        elseif(target STREQUAL "p1193_challenges")
            set(p1193_source tests/p1193/production/challenges.c)
        elseif(target STREQUAL "p1193_census")
            set(p1193_source tests/p2567/p1193_census.c)
        else()
            set(p1193_source tests/p1193/production/observe.c)
        endif()
        add_executable(${target} ${p1193_source})
        target_include_directories(${target} PRIVATE src)
        target_compile_options(${target} PRIVATE -UNDEBUG)
        target_link_libraries(${target} PRIVATE
            newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_compile_definitions(p1193_census PRIVATE C256_CANDIDATE)
    target_compile_options(p1193_census PRIVATE -fno-pie)
    target_link_options(p1193_census PRIVATE -no-pie
        -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free
        -Wl,--wrap=nl_semantic_create -Wl,--wrap=nl_sem_clone
        -Wl,--wrap=nl_semantic_destroy -Wl,--wrap=nl_sem_commit)
    add_executable(p1193_oom tests/p1184/safety.c)
    target_compile_definitions(p1193_oom PRIVATE P1184_OOM)
    target_include_directories(p1193_oom PRIVATE src)
    target_compile_options(p1193_oom PRIVATE -UNDEBUG -fno-pie)
    target_link_options(p1193_oom PRIVATE -no-pie
        -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    target_link_libraries(p1193_oom PRIVATE
        newlang_semantic newlang_parser newlang_checked_c_node)
    add_executable(p1193_signature_auth
        tests/p1193/signature-auth/challenges.c)
    target_include_directories(p1193_signature_auth PRIVATE src)
    target_compile_options(p1193_signature_auth PRIVATE -UNDEBUG)
    target_link_libraries(p1193_signature_auth PRIVATE
        newlang_semantic newlang_parser newlang_checked_c_node)
    add_executable(p1193_signature_oom tests/p1193/signature-auth/oom.c)
    target_include_directories(p1193_signature_oom PRIVATE src)
    target_compile_options(p1193_signature_oom PRIVATE -UNDEBUG -fno-pie)
    target_link_options(p1193_signature_oom PRIVATE -no-pie
        -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    target_link_libraries(p1193_signature_oom PRIVATE
        newlang_semantic newlang_parser newlang_checked_c_node)
    foreach(profile 01-return-left 02-return-right 03-both-return 04-return-if 80-normal-control)
        add_test(NAME p1193_${profile}_current.unit COMMAND p1193_roles
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/c256/sources/${profile}.nl")
        add_test(NAME p1193_${profile}_census.unit COMMAND p1193_census
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/c256/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-return-left 02-return-right 03-both-return 04-return-if)
        add_test(NAME p1193_${profile}_oom.unit COMMAND p1193_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/c256/sources/${profile}.nl")
        set_tests_properties(p1193_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE)
    endforeach()
    foreach(profile 90-wrong-return-type 91-helper-break 95-mixed-result-binding)
        set(p1193_boundary "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/production/boundary.py")
        if(profile STREQUAL "95-mixed-result-binding")
            set(p1193_boundary "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1208/boundary95_transition.py")
        endif()
        add_test(NAME p1193_${profile}_boundary.unit COMMAND "${Python3_EXECUTABLE}"
            "${p1193_boundary}"
            "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p1193_observe>" "${profile}")
    endforeach()
    add_test(NAME p1193_return_auth.unit COMMAND p1193_challenges
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/c256/sources")
    add_test(NAME p1193_signature_return_auth.unit COMMAND p1193_signature_auth
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/signature-auth/return.nl")
    add_test(NAME p1193_signature_normal_auth.unit COMMAND p1193_signature_auth
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/signature-auth/normal.nl")
    add_test(NAME p1193_signature_census.unit COMMAND p1193_census
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/signature-auth/return.nl")
    add_test(NAME p1193_signature_oom.unit COMMAND p1193_signature_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/signature-auth/return.nl")
    set_tests_properties(p1193_signature_oom.unit PROPERTIES RUN_SERIAL TRUE)
    add_test(NAME p1193_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1193/production/run.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p1193_roles>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1193-native")

    add_executable(p1169_safety tests/p1169/safety.c)
    add_executable(p1169_oom tests/p1169/safety.c)
    foreach(target p1169_safety p1169_oom)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic)
        target_compile_options(${target} PRIVATE -UNDEBUG)
    endforeach()
    target_compile_definitions(p1169_oom PRIVATE P1169_OOM)
    target_compile_options(p1169_oom PRIVATE -fno-pie)
    target_link_options(p1169_oom PRIVATE -no-pie -Wl,--wrap=malloc
        -Wl,--wrap=calloc -Wl,--wrap=realloc)
    foreach(profile 01-zero 02-one 03-multiple 04-same-bits 05-high-bound 06-alias-right)
        add_test(NAME p1169_${profile}_current.unit COMMAND p1169_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1169/sources/${profile}.nl")
    endforeach()
    foreach(profile 03-multiple 06-alias-right)
        add_test(NAME p1169_${profile}_oom.unit COMMAND p1169_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1169/sources/${profile}.nl")
        set_tests_properties(p1169_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    add_test(NAME p1169_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1169/run.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1169_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1169-native")
    add_executable(p1158_safety tests/p1158/safety.c)
    target_include_directories(p1158_safety PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(p1158_safety PRIVATE newlang_checked_c_node newlang_semantic)
    target_compile_options(p1158_safety PRIVATE -UNDEBUG)
    foreach(profile 01-add-return-left 02-zero-normal-right 03-sub-return-right 04-one-normal-left)
        add_test(NAME p1158_${profile}_current.unit COMMAND p1158_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1158/sources/${profile}.nl")
    endforeach()
    # Reuse the unchanged P-owned allocator/rollback/named-output machinery.
    foreach(profile 02-zero-normal-right 03-sub-return-right)
        add_test(NAME p1158_${profile}_oom.unit COMMAND p1152_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1158/sources/${profile}.nl")
        set_tests_properties(p1158_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    add_test(NAME p1158_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1158/run-current.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1158_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1158-native")
    add_executable(p1152_safety tests/p1152/safety.c)
    newlang_add_registration_oom(p1152_oom p1152/safety.c hit)
    foreach(target p1152_safety p1152_oom)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic)
        target_compile_options(${target} PRIVATE -UNDEBUG)
    endforeach()
    target_compile_definitions(p1152_oom PRIVATE P1152_OOM)
    target_compile_options(p1152_oom PRIVATE -fno-pie)
    target_link_options(p1152_oom PRIVATE -no-pie -Wl,--wrap=malloc
        -Wl,--wrap=calloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_parser_parse_function_unit
        -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    foreach(profile 01-add-less-true 02-zero-less-false 03-sub-equal-true 04-one-equal-false)
        add_test(NAME p1152_${profile}_current.unit COMMAND p1152_safety
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1152/sources/${profile}.nl")
    endforeach()
    foreach(profile 01-add-less-true 03-sub-equal-true)
        add_test(NAME p1152_${profile}_oom.unit COMMAND p1152_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1152/sources/${profile}.nl")
        set_tests_properties(p1152_${profile}_oom.unit PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
    endforeach()
    add_test(NAME p1152_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1152/run-trial8.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p1152_safety>"
        "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1152-native")
    add_executable(p1098_probe tests/p1098/probe.c)
    newlang_add_registration_oom(p1098_oom p1098/probe.c reached)
    target_compile_definitions(p1098_oom PRIVATE P1098_OOM)
    foreach(target p1098_probe p1098_oom)
        target_link_libraries(${target} PRIVATE newlang_checked_c_node newlang_semantic newlang_parser)
    endforeach()
    target_link_options(p1098_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc
        -Wl,--wrap=calloc -no-pie)
    target_compile_options(p1098_oom PRIVATE -fno-pie)
    target_link_options(p1098_oom PRIVATE
        -Wl,--wrap=nl_parser_parse_function_unit -Wl,--wrap=nl_parser_parse_expression_fragment
        -Wl,--wrap=nl_semantic_check_expression)
    foreach(profile 01-bound 02-inline 03-equal-bits 04-prefix 05-two-originals
                    11-no-caller-write 12-two-roots-no-caller-write)
        if(profile STREQUAL "02-inline")
            set(p1098_args 0 194 112)
        elseif(profile STREQUAL "05-two-originals")
            set(p1098_args 0 251 36)
        elseif(profile STREQUAL "11-no-caller-write")
            set(p1098_args 1 158 237)
        elseif(profile STREQUAL "12-two-roots-no-caller-write")
            set(p1098_args 0 189 28)
        elseif(profile STREQUAL "04-prefix")
            set(p1098_args 1 176 244)
        elseif(profile STREQUAL "03-equal-bits")
            set(p1098_args 1 146 146)
        else()
            set(p1098_args 1 146 229)
        endif()
        add_test(NAME p1098_${profile}.unit COMMAND p1098_probe
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1098/sources/${profile}.nl" ${p1098_args})
    endforeach()
    add_test(NAME p1098_bound_oom.unit COMMAND p1098_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1098/sources/01-bound.nl" 1 146 229)
    add_test(NAME p1098_inline_oom.unit COMMAND p1098_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1098/sources/02-inline.nl" 0 194 112)
    add_test(NAME p1098_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1098/run-v2.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1098")
    add_executable(p1092_observe tests/p1092/observe.c)
    add_executable(p1092_oom tests/p1092/observe.c)
    target_compile_definitions(p1092_oom PRIVATE P1092_OOM)
    foreach(target p1092_observe p1092_oom)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser)
        target_link_options(${target} PRIVATE -Wl,--wrap=nl_fixed_change
            -Wl,--wrap=nl_control_source_break_append)
    endforeach()
    target_link_options(p1092_oom PRIVATE -Wl,--wrap=malloc
        -Wl,--wrap=realloc -Wl,--wrap=calloc -no-pie)
    target_compile_options(p1092_oom PRIVATE -fno-pie)
    foreach(profile 02_bound_index1 04_named_new_value 06_unreachable_continue
                    16_same_nominal_other_original 17_equal_bits_new_fact)
        if(profile STREQUAL "17_equal_bits_new_fact")
            set(p1092_new 46)
        else()
            set(p1092_new 229)
        endif()
        add_test(NAME p1092_${profile}.unit COMMAND p1092_observe
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1092/sources/${profile}.nl"
            1 181 46 ${p1092_new})
    endforeach()
    add_test(NAME p1092_inline_index0.unit COMMAND p1092_observe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1092/sources/03_inline_index0.nl"
        0 93 167 12)
    add_test(NAME p1092_bound_oom.unit COMMAND p1092_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1092/sources/02_bound_index1.nl"
        1 181 46 229)
    add_test(NAME p1092_inline_oom.unit COMMAND p1092_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1092/sources/03_inline_index0.nl"
        0 93 167 12)
    add_test(NAME p1092_source_boundaries.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/p1092_current.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME p1045_two_original_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1055/p1045_forward.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(p1055_profile IN ITEMS 0 1 2 3 4)
        add_test(NAME p1055_old_origin_${p1055_profile}.integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1055/run.py" "$<TARGET_FILE:newlangc>"
            "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${p1055_profile}")
    endforeach()
    foreach(p1058_profile IN ITEMS 0 1)
        add_test(NAME p1058_closed_h_${p1058_profile}.integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1058/run.py" "$<TARGET_FILE:newlangc>"
            "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${p1058_profile}")
    endforeach()
    foreach(p1062_profile IN ITEMS 0 1 2 3 4 5)
        add_test(NAME p1062_h_body_${p1062_profile}.integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1062/run.py" "$<TARGET_FILE:newlangc>"
            "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${p1062_profile}")
    endforeach()
    foreach(p1079_profile IN ITEMS 0 1 2)
        add_test(NAME p1079_field_if_${p1079_profile}.integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1092/p1079_trial8.py"
            "${NEWLANG_BEFORE_GCC_GUARD}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${p1079_profile}")
    endforeach()
    foreach(p1077_profile IN ITEMS 0 1 2)
        add_test(NAME p1077_scoped_writes_${p1077_profile}.integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1077/run-v2.py"
            "${NEWLANG_BEFORE_GCC_GUARD}" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${p1077_profile}")
    endforeach()
    foreach(p1071_profile IN ITEMS 0 1 2)
        add_test(NAME p1071_final_unit_return_${p1071_profile}.integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1071/run.py" "${NEWLANG_BEFORE_GCC_GUARD}"
            "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${p1071_profile}")
    endforeach()
    add_executable(p961_oom tests/p961/oom.c)
    target_include_directories(p961_oom PRIVATE tests/support)
    target_link_libraries(p961_oom PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p961_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p961_reached_oom.unit COMMAND p961_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953/sources/window_true.nl")
    add_executable(p961_output tests/p961/output.c)
    target_include_directories(p961_output PRIVATE tests/support)
    target_link_libraries(p961_output PRIVATE newlang_semantic newlang_parser newlang_checked_c_node newlang_diagnostic)
    target_link_options(p961_output PRIVATE -Wl,--wrap=nl_checked_c_node)
    add_test(NAME p961_named_foreign.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p961/output.py" "$<TARGET_FILE:p961_output>" "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953/sources/window_true.nl")
    add_executable(p961_original tests/p961/original.c)
    target_include_directories(p961_original PRIVATE src tests/support)
    target_link_libraries(p961_original PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    add_test(NAME p961_original_foreign.unit COMMAND p961_original
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953/sources/window_true.nl")
    add_executable(p961_origin tests/p961/origin.c)
    target_include_directories(p961_origin PRIVATE tests/support)
    target_link_libraries(p961_origin PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    foreach(source echo window_true)
        add_test(NAME p961_${source}_origin.unit COMMAND p961_origin
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953/sources/${source}.nl")
    endforeach()
    add_executable(p953_integrity tests/p953/integrity.c)
    target_include_directories(p953_integrity PRIVATE tests/support)
    target_link_libraries(p953_integrity PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    foreach(source echo window_true)
        add_test(NAME p953_${source}_integrity.unit COMMAND p953_integrity
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953/sources/${source}.nl")
        add_test(NAME p953_${source}_oom.unit COMMAND p774_driver_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953/sources/${source}.nl")
    endforeach()
    add_test(NAME p953_source_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953/run.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p953")
    add_executable(p945_integrity tests/p945/integrity.c)
    target_link_libraries(p945_integrity PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    foreach(source dispatch_journal_r1 thermal_recovery_r1)
        add_test(NAME p945_${source}_integrity.unit COMMAND p945_integrity
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p945/sources/${source}.nl")
        add_test(NAME p945_${source}_oom.unit COMMAND p774_driver_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p945/sources/${source}.nl")
    endforeach()
    add_test(NAME p945_source_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p945/run.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p945")
    add_executable(p778_probe tests/p778/probe.c)
    add_executable(p778_gate_test tests/p778/gate_test.c)
    foreach(target p778_probe p778_gate_test)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_link_options(p778_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    foreach(source sensor_spare valve_spare)
        add_test(NAME p778_${source}_gate.unit COMMAND p778_gate_test
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p778/sources/${source}.nl")
    endforeach()
    add_test(NAME p778_r_a_gate.unit COMMAND p778_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p778/external_r776/positive_h_first.nl")
    add_test(NAME p778_driver_oom.unit COMMAND p774_driver_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p778/sources/sensor_spare.nl")
    add_test(NAME p778_source_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p778/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p778_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p778")
    add_executable(p774_probe tests/p774/gate0_probe.c)
    add_executable(p774_gate_test tests/p774/gate_test.c)
    add_executable(p774_driver_oom tests/p774/driver_oom.c)
    foreach(target p774_probe p774_gate_test p774_driver_oom)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    endforeach()
    target_link_options(p774_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    target_link_options(p774_driver_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p774_driver_oom.unit COMMAND p774_driver_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p774/sources/pump_reserve.nl")
    foreach(source pump_reserve scale_reserve)
        add_test(NAME p774_${source}_gate.unit COMMAND p774_gate_test
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p774/sources/${source}.nl")
    endforeach()
    add_test(NAME p774_mixed_owner_copy_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p774/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p774_probe>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p774")
    add_executable(p761_probe tests/p761/probe.c)
    add_executable(p761_metadata_test tests/p761/metadata_test.c)
    add_executable(p761_gate_test tests/p761/gate_test.c)
    add_executable(p761_oom_test tests/p761/oom_test.c)
    foreach(target p761_probe p761_gate_test p761_oom_test p761_metadata_test)
        target_link_libraries(${target} PRIVATE newlang_semantic newlang_parser)
    endforeach()
    target_link_options(p761_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    target_link_options(p761_oom_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    foreach(source limits_h_first tuning_t_first)
        add_test(NAME p761_${source}_proof.unit COMMAND p761_probe valid
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p761/sources/${source}.nl")
        add_test(NAME p761_${source}_oom.unit COMMAND p761_oom_test
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p761/sources/${source}.nl")
    endforeach()
    foreach(foreign foreign_t foreign_h)
        add_test(NAME p761_${foreign}_refusal.unit COMMAND p761_gate_test
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p761/sources/limits_h_first.nl"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p761/controls/${foreign}.nl")
    endforeach()
    add_test(NAME p761_layout_metadata.unit COMMAND p761_metadata_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p761/sources/limits_h_first.nl")
    add_test(NAME p761_cli.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/legacy_loan_current.py" p761 "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p761_probe>")
    add_test(NAME p761_uncalled.unit COMMAND p761_gate_test uncalled
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p761/controls/uncalled.nl")
    add_executable(p752_driver_test tests/p752/driver_test.c)
    target_link_libraries(p752_driver_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p752_driver_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p752_driver_oom.unit COMMAND p752_driver_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/order_h_t.nl")
    add_test(NAME p752_cli.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/cli.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p752_unit_test>" "$<TARGET_FILE:p733_public_probe>")
    add_executable(p752_unit_test tests/p752/unit_test.c)
    target_link_libraries(p752_unit_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(p752_unit_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    foreach(source order_h_t order_t_h two_original_hook)
        add_test(NAME p752_${source}.unit COMMAND p752_unit_test positive
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/${source}.nl")
        add_test(NAME p752_${source}_oom.unit COMMAND p752_unit_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/${source}.nl")
    endforeach()
    foreach(source negative_duplicate_field negative_duplicate_fn negative_fn_collision
                   negative_late_definition negative_unknown_type negative_wrong_copy)
        add_test(NAME p752_${source}.unit COMMAND p752_unit_test negative
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/${source}.nl"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/order_h_t.nl")
    endforeach()
    add_test(NAME p752_placements.unit COMMAND p752_unit_test placement)
    foreach(source negative_foreign_nominal negative_real_read_ref negative_h_fn_collision negative_no_main)
        add_test(NAME p752_${source}.unit COMMAND p752_unit_test negative
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/additional/${source}.nl"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/order_h_t.nl")
    endforeach()
    add_test(NAME p752_multi_input.unit COMMAND p752_unit_test multi
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/order_h_t.nl")
    add_executable(avs_test tests/unit/avs_test.c)
    target_link_libraries(avs_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(avs_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser evidence rejection ownership failures)
        add_test(NAME avs_${group}.unit COMMAND avs_test ${group})
    endforeach()
    add_test(NAME north_star_avs_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/checked_c_avs_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_executable(u8_literal_test tests/unit/u8_literal_test.c)
    add_executable(p497_literal_test tests/p497/literal_test.c)
    target_link_libraries(p497_literal_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(p497_literal_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser values body failures)
        add_test(NAME p497_usize_${group}.unit COMMAND p497_literal_test ${group})
    endforeach()
    add_executable(p497_public_probe tests/p497/public_probe.c)
    target_link_libraries(p497_public_probe PRIVATE newlang_semantic)
    add_test(NAME p497_usize_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p497/frontier_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p497_public_probe>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p497")

    add_executable(fixed_field_test tests/unit/fixed_field_test.c)
    add_executable(recursive_type_test tests/unit/recursive_type_test.c)
    add_test(NAME allocated_node_source.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/allocated_node_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/allocated_node_semantic.nl")
    add_test(NAME heap_link_source.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/heap_link_test.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/heap_link_semantic.nl")
    add_test(NAME heap_link_failures.unit COMMAND allocated_node_test failures
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/heap_link_semantic.nl")
    add_executable(heap_link_test tests/unit/heap_link_test.c)
    target_link_libraries(heap_link_test PRIVATE newlang_checked_c_node newlang_parser)
    add_test(NAME heap_link_evidence.unit COMMAND heap_link_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/heap_link_semantic.nl")
    add_executable(heap_link_support_test tests/unit/heap_link_support_test.c)
    target_link_libraries(heap_link_support_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME heap_link_supporting_claims.unit COMMAND heap_link_support_test)
    add_executable(heap_link_checked_probe tests/integration/heap_link_checked_probe.c)
    target_link_libraries(heap_link_checked_probe PRIVATE newlang_semantic newlang_parser)
    add_executable(heap_link_backend_test tests/unit/heap_link_backend_test.c)
    target_link_libraries(heap_link_backend_test PRIVATE newlang_checked_c_node newlang_parser)
    target_link_options(heap_link_backend_test PRIVATE -Wl,--wrap=malloc)
    add_test(NAME heap_link_backend.unit COMMAND heap_link_backend_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/heap_link_semantic.nl")
    add_test(NAME heap_link_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/heap_link_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:heap_link_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/heap_link_semantic.nl" "${NEWLANG_SANITIZER}")
    add_test(NAME allocated_node_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/allocated_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:allocated_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/allocated_node_semantic.nl" "${NEWLANG_SANITIZER}")
    add_executable(allocated_backend_test tests/unit/allocated_backend_test.c)
    target_link_libraries(allocated_backend_test PRIVATE newlang_checked_c_node newlang_parser)
    target_link_options(allocated_backend_test PRIVATE -Wl,--wrap=malloc)
    add_test(NAME allocated_backend.unit COMMAND allocated_backend_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/allocated_node_semantic.nl")
    add_executable(allocated_checked_probe tests/integration/allocated_checked_probe.c)
    target_link_libraries(allocated_checked_probe PRIVATE newlang_semantic newlang_parser)
    add_executable(handoff_backend_test tests/unit/handoff_backend_test.c)
    target_link_libraries(handoff_backend_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(handoff_backend_test PRIVATE -Wl,--wrap=malloc)
    add_test(NAME live_tail_handoff_backend.unit COMMAND handoff_backend_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_handoff.nl")
    add_executable(handoff_checked_probe tests/integration/handoff_checked_probe.c)
    target_link_libraries(handoff_checked_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME live_tail_handoff_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/handoff_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:handoff_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_handoff.nl" "${NEWLANG_SANITIZER}")
    add_executable(p738_gate_test tests/p738/gate_test.c)
    target_link_libraries(p738_gate_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p738_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p738_no_read_flow.unit COMMAND p738_gate_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/sprout.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/ticket.nl")
    add_test(NAME p738_local_return_existing_controls.unit COMMAND p1217_c276_p733_current
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/sprout.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/ticket.nl")
    foreach(case sprout ticket)
        add_test(NAME p738_${case}_history_oom.unit COMMAND p733_history_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/${case}.nl")
    endforeach()
    add_test(NAME p738_no_read_driver_oom.unit COMMAND p733_driver_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/sprout.nl")
    add_test(NAME p738_source_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/double_consume.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/wrong_backing.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/wrong_domain.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/wrong_root.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/active_loan.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/wrong_receiver.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/reuse_donor.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/no_cleanup.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/wrong_initial_target.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/missing_initial_some.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/read_actual.nl"
    )
    add_test(NAME p738_no_read_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:handoff_checked_probe>" "$<TARGET_FILE:p733_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p738")
    add_executable(p733_gate_test tests/p733/gate_test.c)
    target_link_libraries(p733_gate_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p733_gate_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p733_local_owner_proof.unit COMMAND p1217_c276_p733_current
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/pending.nl" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/cargo.nl")
    add_executable(p733_history_test tests/p733/history_test.c)
    target_link_libraries(p733_history_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p733_history_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    foreach(case pending cargo)
        add_test(NAME p733_${case}_history_oom.unit COMMAND p733_history_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/${case}.nl")
    endforeach()
    add_executable(p733_public_probe tests/p733/public_probe.c)
    add_executable(p733_driver_test tests/p733/driver_test.c)
    target_link_libraries(p733_driver_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p733_driver_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p733_local_owner_driver_oom.unit COMMAND p733_driver_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/pending.nl")
    add_test(NAME p733_local_owner_source_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/double_consume.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/discard_owner.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/missing_member.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/wrong_backing.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/wrong_domain.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/wrong_root.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/active_loan.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/wrong_receiver.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/reuse_donor.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/no_cleanup.nl")
    target_link_libraries(p733_public_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p733_local_owner_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733/native.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:handoff_checked_probe>" "$<TARGET_FILE:p733_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p733")
    add_executable(live_return_backend_test tests/unit/live_return_backend_test.c)
    target_link_libraries(live_return_backend_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(live_return_backend_test PRIVATE -Wl,--wrap=malloc)
    add_test(NAME live_tail_return_backend.unit COMMAND p1217_c275_live_return_backend_current "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_return.nl")
    add_test(NAME live_tail_return_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/live_return_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:handoff_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_return.nl" "${NEWLANG_SANITIZER}")
    add_executable(live_tail_return_test tests/unit/live_tail_return_test.c)
    target_link_libraries(live_tail_return_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(live_tail_return_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group evidence oom)
        add_test(NAME live_tail_return_${group}.unit COMMAND live_tail_return_test ${group} ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_return.nl)
    endforeach()
    add_test(NAME live_tail_return_source.integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/live_tail_return_test.py $<TARGET_FILE:newlangc> ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_return.nl $<TARGET_FILE:live_tail_return_test>)
    add_executable(p2193_owned_probe tests/p2193/probe.c)
    target_link_libraries(p2193_owned_probe PRIVATE newlang_checked_c_node newlang_parser)
    add_test(NAME p2193_whole_transport_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2193/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2193_owned_probe> "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${NEWLANG_SANITIZER}")
    add_test(NAME p2199_owner_choice_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2193_owned_probe> "${CMAKE_C_COMPILER}"
        "${NEWLANG_SANITIZER}")
    add_test(NAME p2199_owner_rejection_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-JOIN.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-EXIT.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-RAW-inner-scope.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-REUSE.nl")
    add_test(NAME p2199_owner_codegen_oom.unit COMMAND custody_source_test codegen-oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/R1-then-true.nl")
    add_executable(p2199_owned_view tests/p2199/owned_view.c)
    target_link_libraries(p2199_owned_view PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2199_owner_view.unit COMMAND p2199_owned_view
        1 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/R1-then-true.nl"
        1 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/R1-then-false.nl"
        2 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/R1-else-true.nl"
        2 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/R1-else-false.nl"
        3 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/R0-true.nl"
        3 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/R0-false.nl"
        0 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/N2-typed-true.nl"
        0 "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/N2-typed-false.nl")
    add_executable(p2204_result_probe tests/p2204/probe.c)
    target_link_libraries(p2204_result_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2204_result_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2204/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2204_result_probe>
        $<TARGET_FILE:p733_driver_test> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(case IN ITEMS u8-ok usize-err direct-result-err known-ok)
        add_test(NAME p2204_result_${case}_oom.unit COMMAND p733_driver_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2204/${case}.nl")
    endforeach()
    add_executable(p2208_writer_result_probe tests/p2208/probe.c)
    target_link_libraries(p2208_writer_result_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2208_writer_result_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2208/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2208_writer_result_probe>
        $<TARGET_FILE:p733_driver_test> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(case IN ITEMS bound-0 bound-1)
        add_test(NAME p2208_writer_result_${case}_oom.unit COMMAND p733_driver_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2208/${case}.nl")
    endforeach()
    add_executable(p2212_writer_helper_probe tests/p2212/probe.c)
    target_link_libraries(p2212_writer_helper_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2212_writer_helper_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2212/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2212_writer_helper_probe>
        $<TARGET_FILE:p733_driver_test> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(case IN ITEMS helper-bound-0 helper-bound-1)
        add_test(NAME p2212_writer_${case}_oom.unit COMMAND p733_driver_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2212/${case}.nl")
    endforeach()
    add_test(NAME p2218_terminal_block_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2099/then-unrendered-27.nl")
    add_test(NAME p2218_terminal_block_oom.unit COMMAND p733_driver_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2099/else-unrendered-29.nl")
    add_executable(p2227_observe tests/p2227/observe.c)
    target_link_libraries(p2227_observe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2227_route7.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2227/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2227_direct_bound_oom.unit COMMAND p733_driver_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2208/replace-bound-control.nl")
    add_test(NAME p2227_u16_namespace_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2227/unused-u16-collision.nl")
    add_executable(p2234_owned tests/p2234/owned.c)
    target_link_libraries(p2234_owned PRIVATE newlang_semantic newlang_parser)
    set(p2234_serial "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2234/serial_rate_guard.pank")
    add_test(NAME p2234_guarded_division.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2234/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe> $<TARGET_FILE:p2234_owned>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2234_guarded_division_rollback.unit COMMAND p2119_owned rollback
        "${p2234_serial}")
    add_test(NAME p2234_guarded_division_named_output.unit COMMAND p694_fault_test
        "${p2234_serial}" "${CMAKE_CURRENT_BINARY_DIR}/p2234-rollback-output.c")
    add_test(NAME p2260_ordinary_integer.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2260/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2271_quotient "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2271/quotient.pank")
    add_test(NAME p2271_assert_check.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2271/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2271_assert_rollback.unit COMMAND p2119_owned rollback
        "${p2271_quotient}")
    add_test(NAME p2271_assert_named_output.unit COMMAND p694_fault_test
        "${p2271_quotient}" "${CMAKE_CURRENT_BINARY_DIR}/p2271-rollback-output.c")
    set(p2271_control "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2271/guarded_control.pank")
    add_test(NAME p2271_assert_perturbation.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2271/perturbations.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2271_assert_control_rollback.unit COMMAND p2119_owned rollback
        "${p2271_control}")
    add_test(NAME p2271_assert_control_named_output.unit COMMAND p694_fault_test
        "${p2271_control}" "${CMAKE_CURRENT_BINARY_DIR}/p2271-control-output.c")
    set(p2271_bounded_normal "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2271/bounded_normal.pank")
    add_test(NAME p2271_assert_arithmetic.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2271/bounds_followup.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2271_assert_bounded_normal_rollback.unit COMMAND p2119_owned rollback
        "${p2271_bounded_normal}")
    add_test(NAME p2271_assert_bounded_normal_named_output.unit COMMAND p694_fault_test
        "${p2271_bounded_normal}" "${CMAKE_CURRENT_BINARY_DIR}/p2271-bounded-normal-output.c")
    set(p2277_shared "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2277/shared.pank")
    add_test(NAME p2277_integer_ranges.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2277/ranges.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2277_integer_ranges_rollback.unit COMMAND p2119_owned rollback
        "${p2277_shared}")
    add_test(NAME p2277_integer_ranges_named_output.unit COMMAND p694_fault_test
        "${p2277_shared}" "${CMAKE_CURRENT_BINARY_DIR}/p2277-range-output.c")
    add_test(NAME p2277_shared_bool.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2277/shared_bool.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2277_range_work tests/p2277/range_work.c)
    target_link_libraries(p2277_range_work PRIVATE newlang_semantic newlang_parser)
    target_link_options(p2277_range_work PRIVATE -Wl,--wrap=nl_checked_node_view)
    add_test(NAME p2277_shared_bool_work.unit COMMAND p2277_range_work
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2277/shared-bool.pank")
    set(p2277_asserted_bool "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2277/shared-bool-assert.pank")
    add_test(NAME p2277_shared_bool_rollback.unit COMMAND p2119_owned rollback
        "${p2277_asserted_bool}")
    add_test(NAME p2277_shared_bool_named_output.unit COMMAND p694_fault_test
        "${p2277_asserted_bool}" "${CMAKE_CURRENT_BINARY_DIR}/p2277-shared-bool-output.c")
    set(p2282_copy "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2282/sole-block-copy.pank")
    add_test(NAME p2282_normal_facts.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2282/normal_facts.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2282_normal_facts_rollback.unit COMMAND p2119_owned rollback
        "${p2282_copy}")
    add_test(NAME p2282_normal_facts_named_output.unit COMMAND p694_fault_test
        "${p2282_copy}" "${CMAKE_CURRENT_BINARY_DIR}/p2282-normal-facts-output.c")
    set(p2287_loop "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2287/loop-carry.pank")
    add_test(NAME p2287_integer_iteration_and_conversion.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2287/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe> $<TARGET_FILE:p1217_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2287_integer_iteration_rollback.unit COMMAND p2119_owned rollback
        "${p2287_loop}")
    add_test(NAME p2287_integer_iteration_named_output.unit COMMAND p694_fault_test
        "${p2287_loop}" "${CMAKE_CURRENT_BINARY_DIR}/p2287-integer-iteration-output.c")
    set(p2287_multi_loop "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2287/multi-carry.pank")
    add_test(NAME p2287_multi_carry_rollback.unit COMMAND p2119_owned rollback
        "${p2287_multi_loop}")
    add_test(NAME p2287_multi_carry_named_output.unit COMMAND p694_fault_test
        "${p2287_multi_loop}" "${CMAKE_CURRENT_BINARY_DIR}/p2287-multi-carry-output.c")
    add_test(NAME p2290_integer_conversions.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2290/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2290_bound "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2290/bound.pank")
    add_test(NAME p2290_integer_conversion_rollback.unit COMMAND p2119_owned rollback
        "${p2290_bound}")
    add_test(NAME p2290_integer_conversion_named_output.unit COMMAND p694_fault_test
        "${p2290_bound}" "${CMAKE_CURRENT_BINARY_DIR}/p2290-conversion-output.c")
    add_executable(p2297_fragment tests/p2297/fragment.c)
    target_link_libraries(p2297_fragment PRIVATE newlang_semantic newlang_parser)
    set(p2297_header "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2297/entry-one.pank")
    add_test(NAME p2297_loop_header_range.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2297/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe> $<TARGET_FILE:p2297_fragment>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2297_loop_header_rollback.unit COMMAND p2119_owned rollback
        "${p2297_header}")
    add_test(NAME p2297_loop_header_named_output.unit COMMAND p694_fault_test
        "${p2297_header}" "${CMAKE_CURRENT_BINARY_DIR}/p2297-loop-header-output.c")
    set(p2297_second "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2297/entry-second.pank")
    add_test(NAME p2297_loop_second_slot_rollback.unit COMMAND p2119_owned rollback
        "${p2297_second}")
    add_test(NAME p2297_loop_second_slot_named_output.unit COMMAND p694_fault_test
        "${p2297_second}" "${CMAKE_CURRENT_BINARY_DIR}/p2297-second-slot-output.c")
    set(p2297_required "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2297/required-lower.pank")
    add_test(NAME p2297_loop_weakened_lower_rollback.unit COMMAND p2119_owned rollback
        "${p2297_required}")
    add_test(NAME p2297_loop_weakened_lower_named_output.unit COMMAND p694_fault_test
        "${p2297_required}" "${CMAKE_CURRENT_BINARY_DIR}/p2297-weakened-lower-output.c")
    set(p2297_candidates "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2297/exit-candidates.pank")
    add_test(NAME p2297_loop_candidate_chain_rollback.unit COMMAND p2119_owned rollback
        "${p2297_candidates}")
    add_test(NAME p2297_loop_candidate_chain_named_output.unit COMMAND p694_fault_test
        "${p2297_candidates}" "${CMAKE_CURRENT_BINARY_DIR}/p2297-candidate-chain-output.c")
    set(p2300_division "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2300/division-only.pank")
    add_test(NAME p2300_loop_range_facts.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2300/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe> $<TARGET_FILE:p2297_fragment>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2300_loop_range_facts_rollback.unit COMMAND p2119_owned rollback
        "${p2300_division}")
    add_test(NAME p2300_loop_range_facts_named_output.unit COMMAND p694_fault_test
        "${p2300_division}" "${CMAKE_CURRENT_BINARY_DIR}/p2300-division-output.c")
    add_test(NAME p2304_contracts.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2304/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2304_assume_named_output.unit COMMAND p694_fault_test
        "${p2271_quotient}" "${CMAKE_CURRENT_BINARY_DIR}/p2304-assume-output.c" assume)
    set(p2307_ordered "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2307/ordered-usize.nl")
    add_test(NAME p2307_lexical_loan.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2307/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2307_lexical_loan_rollback.unit COMMAND p2119_owned rollback
        "${p2307_ordered}")
    add_test(NAME p2307_lexical_loan_named_output.unit COMMAND p694_fault_test
        "${p2307_ordered}" "${CMAKE_CURRENT_BINARY_DIR}/p2307-lexical-loan-output.c")
    add_test(NAME p2307_lexical_loan_assume_named_output.unit COMMAND p694_fault_test
        "${p2307_ordered}" "${CMAKE_CURRENT_BINARY_DIR}/p2307-lexical-loan-assume-output.c" assume)
    add_test(NAME p2311_integer_loan_control.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2311/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(p2311_case IN ITEMS r2308/r02_store_then_read r2303/01-div-order-copy)
        get_filename_component(p2311_name "${p2311_case}" NAME)
        set(p2311_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2311/${p2311_case}.nl")
        add_test(NAME p2311_${p2311_name}_rollback.unit COMMAND p2119_owned rollback
            "${p2311_source}")
        add_test(NAME p2311_${p2311_name}_named_output.unit COMMAND p694_fault_test
            "${p2311_source}" "${CMAKE_CURRENT_BINARY_DIR}/p2311-${p2311_name}.c")
    endforeach()
    add_test(NAME p2316_integer_ref_helpers.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2316/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2316_pointer_storage_lifetime.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2316/pointer-lifetime/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2316_integer_ref_helpers_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2316/named-write-usize.nl")
    add_test(NAME p2316_pointer_read_named_output.unit COMMAND p694_fault_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2316/pointer-helper-u8.nl"
        "${CMAKE_CURRENT_BINARY_DIR}/p2316-pointer-read.c")
    add_executable(p2320_option_probe tests/p2320/probe.c)
    target_link_libraries(p2320_option_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2320_option_values.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2320/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2320_option_probe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2320_option_registration_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2320/fixtures/spec-construct.nl")
    add_test(NAME p2320_option_named_output.unit COMMAND p694_fault_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2320/fixtures/spec-construct.nl"
        "${CMAKE_CURRENT_BINARY_DIR}/p2320-option.c")
    add_executable(p2324_sum_probe tests/p2324/probe.c)
    target_link_libraries(p2324_sum_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2324_closed_sum.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2324/run.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p2324_sum_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2324_closed_sum_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2324/source/rollback.nl")
    add_test(NAME p2324_closed_sum_named_output.unit COMMAND p694_fault_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2324/source/rollback.nl"
        "${CMAKE_CURRENT_BINARY_DIR}/p2324-sum.c")
    add_test(NAME p2324_sum_cycle_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2324/first/wrapped-cycle.nl")
    add_executable(p2327_sum_loan_probe tests/p2327/probe.c)
    target_link_libraries(p2327_sum_loan_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p2327_copy_sum_transport.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2327_owned_occurrence.unit COMMAND p2327_sum_loan_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/first/reading-entry.nl")
    add_test(NAME p2327_payload_place_identity.unit COMMAND p2327_sum_loan_probe
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/repair/payload-place.nl" places)
    add_test(NAME p2327_copy_sum_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/borrow-rollback.nl")
    add_test(NAME p2327_copy_sum_named_output.unit COMMAND p694_fault_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/borrow-rollback.nl"
        "${CMAKE_CURRENT_BINARY_DIR}/p2327-sum.c")
    add_test(NAME p2327_copy_sum_cycle_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/first/cycle.nl")
    add_test(NAME p2327_tag_reobservation_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/repair/tag-and-store.nl")
    add_test(NAME p2327_tag_whole_conflict_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2327/repair/tag-then-whole-direct.nl")
    add_executable(p2412_scoped_ref_owned tests/p2412/owned.c)
    target_link_libraries(p2412_scoped_ref_owned PRIVATE newlang_semantic)
    add_test(NAME p2412_completed_scoped_refs.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2412/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        $<TARGET_FILE:p2412_scoped_ref_owned>)
    add_test(NAME p2412_scoped_array_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2412/array-helper.nl")
    add_test(NAME p2412_scoped_sum_named_output.unit COMMAND p694_fault_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2412/sum-helper.nl"
        "${CMAKE_CURRENT_BINARY_DIR}/p2412-scoped-sum.c" resource)
    set(p2412_borrowed_match "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2412/borrowed-match-helper.nl")
    add_test(NAME p2412_borrowed_match_rollback.unit COMMAND p2119_owned rollback
        "${p2412_borrowed_match}")
    add_test(NAME p2412_borrowed_match_named_output.unit COMMAND p694_fault_test
        "${p2412_borrowed_match}" "${CMAKE_CURRENT_BINARY_DIR}/p2412-borrowed-match.c" resource)
    add_test(NAME p2331_integer_loops_and_ranges.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2331/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2399_integer_divrem_result_ranges.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2399/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2344_bool_and_array_diagnostics.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2344/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(p2331_case IN ITEMS proposal-usize-break width-rollback)
        set(p2331_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2331/${p2331_case}.nl")
        add_test(NAME p2331_${p2331_case}_rollback.unit COMMAND p2119_owned rollback
            "${p2331_source}")
        add_test(NAME p2331_${p2331_case}_named_output.unit COMMAND p694_fault_test
            "${p2331_source}" "${CMAKE_CURRENT_BINARY_DIR}/p2331-${p2331_case}.c")
    endforeach()
    add_test(NAME p2338_observed_integer_order.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2338/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2338_distance "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2338/checked-distance.nl")
    add_test(NAME p2338_distance_rollback.unit COMMAND p2119_owned rollback
        "${p2338_distance}")
    add_test(NAME p2338_distance_named_output.unit COMMAND p694_fault_test
        "${p2338_distance}" "${CMAKE_CURRENT_BINARY_DIR}/p2338-distance.c")
    add_test(NAME p2338_fixed_array_spans.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2338/array.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2338_array "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2338/array-option-replace.nl")
    add_test(NAME p2338_array_rollback.unit COMMAND p2119_owned rollback
        "${p2338_array}")
    add_test(NAME p2338_array_named_output.unit COMMAND p694_fault_test
        "${p2338_array}" "${CMAKE_CURRENT_BINARY_DIR}/p2338-array.c")
    set(p2338_other_length "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2338/array-other-length-fault.nl")
    add_test(NAME p2338_other_length_rollback.unit COMMAND p2119_owned rollback
        "${p2338_other_length}")
    add_test(NAME p2338_other_length_named_output.unit COMMAND p694_fault_test
        "${p2338_other_length}" "${CMAKE_CURRENT_BINARY_DIR}/p2338-other-length.c")
    set(p2338_cases same-span-fault copied-extent-fault)
    set(p2338_fault_modes resource range-resource)
    foreach(p2338_case p2338_fault_mode IN ZIP_LISTS p2338_cases p2338_fault_modes)
        set(p2338_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2338/array-${p2338_case}.nl")
        add_test(NAME p2338_array_${p2338_case}_rollback.unit COMMAND p2119_owned rollback
            "${p2338_source}")
        add_test(NAME p2338_array_${p2338_case}_named_output.unit COMMAND p694_fault_test
            "${p2338_source}" "${CMAKE_CURRENT_BINARY_DIR}/p2338-${p2338_case}.c"
            "${p2338_fault_mode}")
    endforeach()
    add_test(NAME p2363_array_write_loop.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2363/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2363_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2363/public.nl")
    add_test(NAME p2363_array_write_loop_rollback.unit COMMAND p2119_owned rollback
        "${p2363_input}")
    add_test(NAME p2363_array_write_loop_named_output.unit COMMAND p694_fault_test
        "${p2363_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2363-loop.c" resource)

    add_test(NAME p2356_exact_grant.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2356/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2356_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2356/mixed.nl")
    add_test(NAME p2356_exact_grant_rollback.unit COMMAND p2119_owned rollback
        "${p2356_input}")
    add_test(NAME p2356_exact_grant_named_output.unit COMMAND p694_fault_test
        "${p2356_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2356-grant.c" resource)
    add_test(NAME p2356_retained_grant.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2356/retained.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2356_retained_grant_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2356/retained-live.nl")
    add_test(NAME p2373_scalar_grant.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2373/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2373_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2373/u16.nl")
    add_test(NAME p2373_scalar_grant_rollback.unit COMMAND p2119_owned rollback
        "${p2373_input}")
    add_test(NAME p2373_scalar_grant_named_output.unit COMMAND p694_fault_test
        "${p2373_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2373-grant.c" resource)
    add_test(NAME p2383_one_resource_result.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2383/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2383_receipt tests/p2383/receipt.c)
    target_link_libraries(p2383_receipt PRIVATE newlang_semantic newlang_parser)
    foreach(p2383_case IN ITEMS one_scalar one_closed_copy)
        set(p2383_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2383/${p2383_case}.nl")
        add_test(NAME p2383_${p2383_case}_receipt.unit COMMAND p2383_receipt
            "${p2383_input}")
        add_test(NAME p2383_${p2383_case}_rollback.unit COMMAND p2119_owned rollback
            "${p2383_input}")
        add_test(NAME p2383_${p2383_case}_named_output.unit COMMAND p694_fault_test
            "${p2383_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2383-${p2383_case}.c" resource)
    endforeach()
    add_test(NAME p2391_composed_exact_grants.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2391/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2391_two_calls_receipts.unit COMMAND p2383_receipt
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2391/repeat.nl" 2)
    set(p2391_fault_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2391/fault.nl")
    add_test(NAME p2391_two_resources_rollback.unit COMMAND p2119_owned rollback
        "${p2391_fault_input}")
    add_test(NAME p2391_two_resources_named_output.unit COMMAND p694_fault_test
        "${p2391_fault_input}"
        "${CMAKE_CURRENT_BINARY_DIR}/p2391-fault.c" resource)
    add_test(NAME p2397_scoped_nominal_closed_returns.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2397_grant_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/grant-return.nl")
    add_test(NAME p2397_closed_return_rollback.unit COMMAND p2119_owned rollback
        "${p2397_grant_input}")
    add_test(NAME p2397_closed_return_named_output.unit COMMAND p694_fault_test
        "${p2397_grant_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2397-grant.c" resource)
    foreach(p2397_case IN ITEMS closed-prefix caller-exit)
        add_test(NAME p2397_${p2397_case}_repair.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/repair.py"
            "${p2397_case}" "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    endforeach()
    add_executable(p2397_if_field_replay tests/p2397/if_field_replay.c)
    target_include_directories(p2397_if_field_replay PRIVATE src)
    target_link_libraries(p2397_if_field_replay PRIVATE newlang_semantic)
    set(p2404_match_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2404/two-normal-match.nl")
    add_test(NAME p2397_if_field_replay_owned.unit COMMAND p2397_if_field_replay
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/all-return-unchanged-arm.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/all-return-read-arm.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/all-return-early-sibling.nl"
        "${p2404_match_input}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2404/nested-return.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2404/if-match-return.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2404/match-if-return.nl")
    add_test(NAME p2404_checked_control_exits.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2404/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2404_copy_match_rollback.unit COMMAND p2119_owned rollback
        "${p2404_match_input}")
    add_test(NAME p2404_copy_match_named_output.unit COMMAND p694_fault_test
        "${p2404_match_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2404-match.c" resource)
    add_executable(p2410_match_owned tests/p2410/owned.c)
    target_include_directories(p2410_match_owned PRIVATE src)
    target_link_libraries(p2410_match_owned PRIVATE newlang_semantic)
    add_test(NAME p2410_match_exits.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2410/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "$<TARGET_FILE:p2410_match_owned>")
    set(p2410_match_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2410/mixed-return.nl")
    add_test(NAME p2410_match_rollback.unit COMMAND p2119_owned rollback
        "${p2410_match_input}")
    add_test(NAME p2410_match_named_output.unit COMMAND p694_fault_test
        "${p2410_match_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2410-match.c" resource)
    add_test(NAME p2421_allocation_sites.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2421/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2421_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2421/borrowed-arm.nl")
    add_test(NAME p2421_allocation_sites_rollback.unit COMMAND p2119_owned rollback
        "${p2421_input}")
    add_test(NAME p2421_allocation_sites_named_output.unit COMMAND p694_fault_test
        "${p2421_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2421-sites.c" resource)
    add_test(NAME p2422_join.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2422/join.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2422_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2422/join.nl")
    add_test(NAME p2422_join_rollback.unit COMMAND p2119_owned rollback "${p2422_input}")
    add_test(NAME p2422_join_named_output.unit COMMAND p694_fault_test
        "${p2422_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2422-join.c" resource)
    add_test(NAME p2422_helper.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2422/helper.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2422_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2422/helper.nl")
    # The parts together take every failure point once.
    foreach(p2422_part 0 1 2 3 4)
        add_test(NAME p2422_helper_rollback_${p2422_part}.unit COMMAND p2119_owned rollback
            "${p2422_input}" ${p2422_part} 5)
        list(APPEND p2422_helper_rollback p2422_helper_rollback_${p2422_part}.unit)
    endforeach()
    add_test(NAME p2422_helper_named_output.unit COMMAND p694_fault_test
        "${p2422_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2422-helper.c" resource)
    add_test(NAME p2430_carried_proof.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2430/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2430_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2430/carry.nl")
    add_test(NAME p2430_carried_proof_rollback.unit COMMAND p2119_owned rollback "${p2430_input}")
    add_test(NAME p2430_carried_proof_named_output.unit COMMAND p694_fault_test
        "${p2430_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2430-carry.c" resource)
    add_test(NAME p2435_value_places.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2435/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set_tests_properties(p2435_value_places.integration PROPERTIES TIMEOUT 180)
    foreach(p2429_part forms random)
        add_test(NAME p2429_allocations_${p2429_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2429/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2429_part})
    endforeach()
    foreach(p2429_part shapes random rules)
        add_test(NAME p2429_links_${p2429_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2429/links.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2429_part})
        set_tests_properties(p2429_links_${p2429_part}.integration PROPERTIES TIMEOUT 300)
    endforeach()
    set(p2429_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2429/shared.nl")
    # #2453: ASan exceeded 90 s. Keep that limit and every failure point.
    if(NEWLANG_SANITIZER STREQUAL "address")
        foreach(part RANGE 0 3)
            add_test(NAME p2429_allocations_rollback_${part}.unit COMMAND p2119_owned rollback
                "${p2429_input}" ${part} 4)
        endforeach()
    else()
        add_test(NAME p2429_allocations_rollback.unit COMMAND p2119_owned rollback "${p2429_input}")
    endif()
    add_test(NAME p2429_allocations_named_output.unit COMMAND p694_fault_test
        "${p2429_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2429-shared.c" resource)
    set(p2429_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2429/links.nl")
    add_test(NAME p2429_links_rollback.unit COMMAND p2119_owned rollback "${p2429_input}")
    add_test(NAME p2429_links_named_output.unit COMMAND p694_fault_test
        "${p2429_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2429-links.c" resource)
    foreach(p2455_part forms random)
        add_test(NAME p2455_exchange_${p2455_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2455/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2455_part})
    endforeach()
    set(p2455_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2455/ends.nl")
    set(p2455_exchange_rollback)
    foreach(p2455_part RANGE 0 3)
        add_test(NAME p2455_exchange_rollback_${p2455_part}.unit COMMAND p2119_owned rollback
            "${p2455_input}" ${p2455_part} 4)
        list(APPEND p2455_exchange_rollback p2455_exchange_rollback_${p2455_part}.unit)
    endforeach()
    add_test(NAME p2455_exchange_named_output.unit COMMAND p694_fault_test
        "${p2455_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2455-ends.c" resource)
    add_test(NAME p2463_linked_calls.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2463/calls.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2463_transferred_owners.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2463/calls.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" owners)
    add_test(NAME p2468_affine_sums.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2468/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2479_carried_grants.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2479/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2469_link_read_choices.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2469/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_reference_pointers.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2492_carried_ranges.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2492/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2492_span_parameters.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2492/span_parameters.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2492_span_relations.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2492/span_relations.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2507_heap_arrays.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2507/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2507_allocation_choices.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2507/choices.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2507_operand_exits.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2507/exits.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2507_heap_array_forms.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2507/forms.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2491_copy_elements.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2491/copy_elements.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2514_c_library.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2514/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2531_call_c.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2531/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2554_proof_limit.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2554/run.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2569_kept_fields.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2569/keep.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_packed.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/packed.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_compare.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/compare.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_integers.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/integers.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_messages.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/messages.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2557_names.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/names.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2567_calls.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/calls.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2557_leaves.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/leaves.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_address.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/address.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2567_long.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/long.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2545_linear_memory.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2545/run.py"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2543_unused_types.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/unused.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2543_old_value.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/old_value.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2543_operands.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/operands.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2543_quantity.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/quantity.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_specialized_programs.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/specialized/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_pointer_loans.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/specialized/loans.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_same_owner.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/same_owner.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_unchecked.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/specialized/unchecked.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(kind owner unchecked)
        set(p2476_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/specialized/${kind}.nl")
        add_test(NAME p2476_${kind}_rollback.unit COMMAND p2119_owned rollback "${p2476_source}")
        add_test(NAME p2476_${kind}_named_output.unit COMMAND p694_fault_test
            "${p2476_source}" "${CMAKE_CURRENT_BINARY_DIR}/p2476-${kind}-output.c")
        set_tests_properties(p2476_${kind}_rollback.unit p2476_${kind}_named_output.unit
            PROPERTIES TIMEOUT 180)
    endforeach()
    add_test(NAME p2524_checked_calls.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2524/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2506_field_reads.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2506/fields.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(part RANGE 5)
        add_test(NAME p2506_loop_relations_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2506/loops.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    add_test(NAME p2506_loop_choices.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2506/choices.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(part RANGE 2)
        add_test(NAME p2525_relations_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2525/relations.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 places)
        add_test(NAME p2533_owner_sums_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2533/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 2 errors)
        add_test(NAME p2544_loop_returns_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2544/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 2 believed owners)
        add_test(NAME p2555_written_returns_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2555/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 2 3 nested errors)
        add_test(NAME p2556_element_refs_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2556/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    add_executable(p2476_release_region tests/p2476/release_region.c)
    target_link_libraries(p2476_release_region PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p2476_release_region PRIVATE -Wl,--wrap=nl_raw_apply)
    add_test(NAME p2476_release_region.unit COMMAND p2476_release_region
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/two_releases.nl")
    add_test(NAME p2476_refusal_codes.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/refusals.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2476_product_results.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/product_results.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2476_helper_choice.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/helper_choice.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2475_selected_link_writes.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2475/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2475_path_limits.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2475/limits.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2493_ended_choices.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2493/run.py" repeated
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2493_left_choices.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2493/run.py" left
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2493_skipped_arms.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2493/arms.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2493_kept_relations.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2493/relations.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2489_pattern_names.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2489/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2447_unknown_index.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2447/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2447_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2447/helper.nl")
    add_test(NAME p2447_unknown_index_rollback.unit COMMAND p2119_owned rollback "${p2447_input}")
    add_test(NAME p2447_unknown_index_named_output.unit COMMAND p694_fault_test
        "${p2447_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2447-helper.c" resource)
    add_test(NAME p2437_loop_places.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2437/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2437_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2437/places.nl")
    # The parts together take every failure point once.
    foreach(p2437_part 0 1)
        add_test(NAME p2437_loop_places_rollback_${p2437_part}.unit COMMAND p2119_owned rollback
            "${p2437_input}" ${p2437_part} 2)
        list(APPEND p2437_loop_places_rollback p2437_loop_places_rollback_${p2437_part}.unit)
    endforeach()
    add_test(NAME p2437_loop_places_named_output.unit COMMAND p694_fault_test
        "${p2437_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2437-places.c" resource)
    add_executable(p2394_loan_owned tests/p2394/owned.c)
    target_include_directories(p2394_loan_owned PRIVATE src)
    target_link_libraries(p2394_loan_owned PRIVATE newlang_semantic)
    add_test(NAME p2394_processing_in_loans.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2394/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "$<TARGET_FILE:p2394_loan_owned>")
    foreach(p2394_case allocation-in-loan borrowed-exit-sweep payload-helper-sweep)
        set(p2394_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2394/${p2394_case}.nl")
        add_test(NAME p2394_${p2394_case}_rollback.unit COMMAND p2119_owned rollback
            "${p2394_input}")
        add_test(NAME p2394_${p2394_case}_named_output.unit COMMAND p694_fault_test
            "${p2394_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2394-${p2394_case}.c" resource)
        list(APPEND p2394_sweeps p2394_${p2394_case}_rollback.unit
            p2394_${p2394_case}_named_output.unit)
    endforeach()
    add_test(NAME p2397_caller_exit_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2397/caller-exit.nl")
    add_test(NAME p2353_copy_break.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2353/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2353_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2353/fault.nl")
    add_test(NAME p2353_copy_break_rollback.unit COMMAND p2119_owned rollback
        "${p2353_input}")
    add_test(NAME p2353_copy_break_named_output.unit COMMAND p694_fault_test
        "${p2353_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2353-copy-break.c" resource)
    add_test(NAME p2343_loan_scalar_control.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2343/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2343_scan "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2343/scan-fault.nl")
    add_test(NAME p2343_loan_scan_rollback.unit COMMAND p2119_owned rollback
        "${p2343_scan}")
    add_test(NAME p2343_loan_scan_named_output.unit COMMAND p694_fault_test
        "${p2343_scan}" "${CMAKE_CURRENT_BINARY_DIR}/p2343-loan-scan.c" resource)
    add_test(NAME p2349_copy_sum_loan.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2349/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2349_sum "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2349/inside.nl")
    add_test(NAME p2349_copy_sum_loan_rollback.unit COMMAND p2119_owned rollback
        "${p2349_sum}")
    add_test(NAME p2349_copy_sum_loan_named_output.unit COMMAND p694_fault_test
        "${p2349_sum}" "${CMAKE_CURRENT_BINARY_DIR}/p2349-copy-sum.c" resource)
    set(p2349_iteration "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2349/loop-fault.nl")
    add_test(NAME p2349_copy_sum_iteration_rollback.unit COMMAND p2119_owned rollback
        "${p2349_iteration}")
    add_test(NAME p2349_copy_sum_iteration_named_output.unit COMMAND p694_fault_test
        "${p2349_iteration}" "${CMAKE_CURRENT_BINARY_DIR}/p2349-copy-sum-iteration.c" resource)
    add_test(NAME p2352_helper_array.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2352/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2352_array "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2352/two_zero_args.nl")
    add_test(NAME p2352_helper_array_rollback.unit COMMAND p2119_owned rollback
        "${p2352_array}")
    add_test(NAME p2352_helper_array_named_output.unit COMMAND p694_fault_test
        "${p2352_array}" "${CMAKE_CURRENT_BINARY_DIR}/p2352-helper-array.c" resource)
    add_test(NAME p2362_arithmetic_call_diagnostic.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2362/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2367_span_bounds.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2367/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2367_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2367/copied-bound.nl")
    add_test(NAME p2367_span_bounds_rollback.unit COMMAND p2119_owned rollback
        "${p2367_input}")
    add_test(NAME p2367_span_bounds_named_output.unit COMMAND p694_fault_test
        "${p2367_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2367-span.c" range-resource)
    add_test(NAME p2377_loop_entry.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2377/run.py"
        $<TARGET_FILE:newlangc> "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(p2377_case IN ITEMS read write)
        set(p2377_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2377/${p2377_case}-fault.nl")
        add_test(NAME p2377_${p2377_case}_rollback.unit COMMAND p2119_owned rollback
            "${p2377_input}")
        add_test(NAME p2377_${p2377_case}_named_output.unit COMMAND p694_fault_test
            "${p2377_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2377-${p2377_case}.c" resource)
    endforeach()
    add_executable(packet_fork_test tests/unit/packet_fork_test.c)
    target_link_libraries(packet_fork_test PRIVATE newlang_semantic newlang_checked_c_node)
    target_link_options(packet_fork_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group evidence oom)
        add_test(NAME packet_fork_${group}.unit COMMAND packet_fork_test ${group} ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_packet_fork.nl)
    endforeach()
    add_test(NAME packet_fork_source.integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/packet_fork_test.py $<TARGET_FILE:newlangc> ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_packet_fork.nl $<TARGET_FILE:packet_fork_test>)
    add_executable(packet_retention_test tests/unit/packet_retention_test.c)
    target_link_libraries(packet_retention_test PRIVATE newlang_semantic newlang_checked_c_node)
    target_link_options(packet_retention_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group evidence oom)
        add_test(NAME packet_retention_${group}.unit COMMAND packet_retention_test ${group} ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_packet_retained.nl)
    endforeach()
    add_test(NAME packet_retention_source.integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/packet_retention_test.py $<TARGET_FILE:newlangc> ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_packet_retained.nl $<TARGET_FILE:packet_retention_test>)
    add_executable(custody_source_test tests/unit/custody_source_test.c)
    target_link_libraries(custody_source_test PRIVATE newlang_semantic newlang_checked_c_node)
    target_link_options(custody_source_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group evidence oom)
        add_test(NAME custody_source_${group}.unit COMMAND custody_source_test ${group} ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_custody.nl)
    endforeach()
    add_test(NAME custody_source.integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/custody_source_test.py $<TARGET_FILE:newlangc> ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_custody.nl $<TARGET_FILE:custody_source_test>)
    add_executable(custody_checked_probe tests/integration/custody_checked_probe.c)
    target_link_libraries(custody_checked_probe PRIVATE newlang_semantic)
    add_test(NAME custody_codegen_oom.unit COMMAND custody_source_test codegen-oom ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_custody.nl)
    add_test(NAME custody_native.integration
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/custody_native_test.py
        $<TARGET_FILE:newlangc> $<TARGET_FILE:custody_checked_probe> ${CMAKE_C_COMPILER}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_custody.nl ${NEWLANG_SANITIZER})
    add_executable(custody_definition_test tests/unit/custody_definition_test.c)
    target_link_libraries(custody_definition_test PRIVATE newlang_semantic)
    target_link_options(custody_definition_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group evidence oom)
        add_test(NAME custody_definition_${group}.unit COMMAND custody_definition_test ${group} ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_custody.nl)
    endforeach()
    add_test(NAME custody_source_hold.integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/custody_source_hold_test.py $<TARGET_FILE:newlangc> ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_custody.nl $<TARGET_FILE:custody_definition_test>)
    add_executable(typed_owner_test tests/unit/typed_owner_test.c)
    target_link_libraries(typed_owner_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(typed_owner_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group definition evidence precision faults)
        add_test(NAME typed_owner_${group}.unit COMMAND typed_owner_test ${group} ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_handoff.nl)
    endforeach()
    add_test(NAME typed_owner_source.integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/typed_owner_test.py $<TARGET_FILE:newlangc> ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/live_tail_handoff.nl $<TARGET_FILE:typed_owner_test> ${CMAKE_C_COMPILER} ${NEWLANG_SANITIZER})

    add_executable(two_heap_checked_probe tests/integration/two_heap_checked_probe.c)
    target_link_libraries(two_heap_checked_probe PRIVATE newlang_semantic newlang_parser)
    add_executable(two_heap_backend_test tests/unit/two_heap_backend_test.c)
    target_link_libraries(two_heap_backend_test PRIVATE newlang_checked_c_node newlang_parser)
    target_link_options(two_heap_backend_test PRIVATE -Wl,--wrap=malloc)
    add_test(NAME two_heap_backend_lifecycle.unit COMMAND two_heap_backend_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl")
    add_test(NAME two_heap_backend.unit COMMAND heap_link_backend_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl")
    add_test(NAME two_heap_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/two_heap_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:two_heap_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl" "${NEWLANG_SANITIZER}")
    add_executable(two_heap_test tests/unit/two_heap_test.c)
    target_link_libraries(two_heap_test PRIVATE newlang_checked_c_node newlang_parser)
    add_test(NAME two_heap_fields.unit COMMAND two_heap_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl")
    add_test(NAME two_heap_lifecycle.unit COMMAND allocated_join_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl")
    add_test(NAME two_heap_failures.unit COMMAND allocated_node_test failures
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl")
    add_test(NAME two_heap_source.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/two_heap_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl" "$<TARGET_FILE:two_heap_test>")
    add_executable(captured_closure_test tests/unit/captured_closure_test.c)
    target_link_libraries(captured_closure_test PRIVATE newlang_checked_c_node)
    target_link_options(captured_closure_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    foreach(sites IN ITEMS 2 3 5)
        if(sites EQUAL 2)
            set(closure_fixture two_allocation_no_links)
        elseif(sites EQUAL 3)
            set(closure_fixture three_allocation_no_links)
        else()
            set(closure_fixture five_allocation_closure_probe)
        endif()
        add_test(NAME captured_closure_${sites}_worlds.unit COMMAND captured_closure_test evidence
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/${closure_fixture}.nl" ${sites})
    endforeach()
    foreach(group IN ITEMS poison oom checker-oom)
        add_test(NAME captured_closure_${group}.unit COMMAND captured_closure_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/five_allocation_closure_probe.nl")
    endforeach()
    add_test(NAME captured_closure_source.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/captured_closure_test.py"
        "$<TARGET_FILE:captured_closure_test>" "$<TARGET_FILE:newlangc>")
    add_test(NAME five_root_evidence.unit COMMAND captured_closure_test full-evidence
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/five_root_three_field.nl" 5)
    foreach(group IN ITEMS poison oom checker-oom)
        add_test(NAME five_root_${group}.unit COMMAND captured_closure_test full-${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/five_root_three_field.nl")
    endforeach()
    add_test(NAME five_root_source.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/five_root_source_test.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:captured_closure_test>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(five_checked_probe tests/integration/five_checked_probe.c)
    target_link_libraries(five_checked_probe PRIVATE newlang_semantic newlang_parser)
    add_executable(five_backend_test tests/unit/five_backend_test.c)
    target_link_libraries(five_backend_test PRIVATE newlang_checked_c_node newlang_parser)
    target_link_options(five_backend_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    add_test(NAME five_root_backend.unit COMMAND five_backend_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/five_root_three_field.nl")
    add_test(NAME five_root_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/five_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:five_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/five_root_three_field.nl" "${NEWLANG_SANITIZER}")
    add_executable(allocated_join_test tests/unit/allocated_join_test.c)
    target_link_libraries(allocated_join_test PRIVATE newlang_checked_c_node newlang_parser)
    add_test(NAME allocated_join_evidence.unit COMMAND allocated_join_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/nested_allocation_join.nl")
    add_test(NAME allocated_join_failures.unit COMMAND allocated_node_test failures
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/nested_allocation_join.nl")
    add_test(NAME allocated_join_source.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/allocated_join_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/nested_allocation_join.nl")
    add_executable(allocated_node_test tests/unit/allocated_node_test.c)
    target_link_libraries(allocated_node_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(allocated_node_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group evidence operands failures)
        add_test(NAME allocated_node_${group}.unit COMMAND allocated_node_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/allocated_node_semantic.nl")
    endforeach()
    add_executable(p466_public_probe tests/p466/public_probe.c)
    target_link_libraries(p466_public_probe PRIVATE newlang_semantic)
    add_test(NAME p466_composition.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p466/composition_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p466_public_probe>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p466" "${NEWLANG_SANITIZER}")
    add_executable(p471_public_probe tests/p471/public_probe.c)
    target_link_libraries(p471_public_probe PRIVATE newlang_semantic)
    add_test(NAME p471_crossroot_frontier.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p471/frontier_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p471_public_probe>"
        "$<TARGET_FILE:node_checked_probe>" "$<TARGET_FILE:node_join_native_probe>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}" "${NEWLANG_SANITIZER}")
    set_tests_properties(p471_crossroot_frontier.integration PROPERTIES
        PASS_REGULAR_EXPRESSION "P471 PASS FINITE CROSSROOT: control and both frozen cases observed")
    add_executable(p490_public_probe tests/p490/public_probe.c)
    target_link_libraries(p490_public_probe PRIVATE newlang_semantic)
    add_test(NAME p490_postjoin_frontier.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p490/frontier_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p490_public_probe>"
        "$<TARGET_FILE:p471_public_probe>" "$<TARGET_FILE:node_join_native_probe>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}" "${NEWLANG_SANITIZER}")
    set_tests_properties(p490_postjoin_frontier.integration PROPERTIES
        PASS_REGULAR_EXPRESSION "P490 C1 PHYSICAL READ PASS; C2 EXPECTED PRECISION STOP")
    add_executable(node_link_test tests/unit/node_link_test.c)
    add_executable(node_initial_test tests/unit/node_initial_test.c)
    target_link_libraries(node_initial_test PRIVATE newlang_checked_c_node)
    target_link_options(node_initial_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    foreach(group controls oom)
        add_test(NAME node_initial_some_${group}.unit COMMAND node_initial_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_initial_some.nl")
    endforeach()
    add_test(NAME node_initial_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/node_initial_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:node_initial_test>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${NEWLANG_SANITIZER}")
    add_executable(node_join_native_test tests/unit/node_join_native_test.c)
    target_link_libraries(node_join_native_test PRIVATE newlang_checked_c_node)
    target_link_options(node_join_native_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    add_test(NAME node_join_native_carrier.unit COMMAND node_join_native_test controls
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_join_carrier_gate.nl")
    add_test(NAME node_join_native_oom.unit COMMAND node_join_native_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_join_same_locator.nl")
    add_test(NAME node_join_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/node_join_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:node_join_native_probe>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${NEWLANG_SANITIZER}")
    add_executable(node_join_native_probe tests/integration/node_join_native_probe.c)
    target_link_libraries(node_join_native_probe PRIVATE newlang_semantic)
    add_executable(node_checked_probe tests/integration/node_checked_probe.c)
    target_link_libraries(node_checked_probe PRIVATE newlang_semantic)
    add_executable(checked_c_node_test tests/unit/checked_c_node_test.c)
    target_link_libraries(checked_c_node_test PRIVATE newlang_checked_c_node)
    target_link_options(checked_c_node_test PRIVATE -Wl,--wrap=malloc)
    add_test(NAME checked_c_node.unit COMMAND checked_c_node_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_link_semantic.nl")
    target_link_libraries(node_link_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(node_link_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    add_executable(node_join_proof_test tests/unit/node_join_proof_test.c)
    target_link_libraries(node_join_proof_test PRIVATE newlang_semantic)
    target_link_options(node_join_proof_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    foreach(case two_normal_join join_both_arms join_same_locator join_post_write)
        add_test(NAME node_${case}_public_proof.unit COMMAND node_join_proof_test evidence
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_${case}.nl")
    endforeach()
    foreach(group negative oom)
        add_test(NAME node_join_public_${group}.unit COMMAND node_join_proof_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_join_same_locator.nl")
    endforeach()
    add_executable(node_join_test tests/unit/node_join_test.c)
    target_link_libraries(node_join_test PRIVATE newlang_checked_c_node newlang_parser)
    target_link_options(node_join_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=calloc)
    foreach(case two_normal_join join_actual_none join_other_original join_both_arms join_clear_occurrence join_saved_copy join_same_locator join_post_write)
        add_test(NAME node_${case}.unit COMMAND node_join_test evidence
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_${case}.nl")
    endforeach()
    foreach(group negatives owner private-ids dependencies oom)
        add_test(NAME node_join_${group}.unit COMMAND node_join_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_two_normal_join.nl")
    endforeach()
    add_test(NAME node_join_both_public_oom.unit COMMAND node_join_proof_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_join_both_arms.nl")
    add_test(NAME node_join_both_issuer_oom.unit COMMAND node_join_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_join_both_arms.nl")
    add_test(NAME node_join_owned_poison.unit COMMAND node_join_test proof-poison
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_join_same_locator.nl")
    add_test(NAME node_join_source.integration
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/node_join_source_test.py"
            $<TARGET_FILE:newlangc> $<TARGET_FILE:node_join_test>
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(group evidence transitions dependencies negatives liveness resource failures)
        add_test(NAME node_link_${group}.unit COMMAND node_link_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_link_semantic.nl")
    endforeach()
    add_test(NAME node_topology.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/node_topology_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:node_checked_probe>"
        "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_link_semantic.nl"
        "${NEWLANG_SANITIZER}")
    add_test(NAME node_link_source.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/node_link_source_test.py"
        "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_link_semantic.nl"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    target_link_libraries(recursive_type_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(recursive_type_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser identity source cycle negatives failures)
        add_test(NAME recursive_type_${group}.unit COMMAND recursive_type_test ${group})
    endforeach()
    add_test(NAME recursive_declaration.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/recursive_declaration_test.py"
        "$<TARGET_FILE:newlangc>")
    target_link_libraries(fixed_field_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(fixed_field_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser state evidence dependencies negatives failures resource)
        add_test(NAME fixed_field_${group}.unit COMMAND fixed_field_test ${group})
    endforeach()
    add_test(NAME fixed_field_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/checked_c_fixed_field_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    target_link_libraries(u8_literal_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(u8_literal_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser values body failures)
        add_test(NAME u8_${group}.unit COMMAND u8_literal_test ${group})
    endforeach()
    add_executable(nested_u8_checked_probe tests/integration/nested_u8_checked_probe.c)
    target_link_libraries(nested_u8_checked_probe PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME nested_u8_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2137/legacy_current.py" nested_u8
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:nested_u8_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/evidence/p419")
    add_executable(u8_call_checked_probe tests/integration/u8_call_checked_probe.c)
    target_link_libraries(u8_call_checked_probe PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME u8_call_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2137/legacy_current.py" u8_call
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:u8_call_checked_probe>" "${CMAKE_C_COMPILER}")
    add_test(NAME north_star_v1_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/checked_c_v1_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME north_star_v0_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/checked_c_v0_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_executable(p589_public_probe tests/p589/public_probe.c)
    target_link_libraries(p589_public_probe PRIVATE newlang_semantic)
    add_executable(p589_gate_test tests/p589/gate_test.c)
    target_link_libraries(p589_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    add_executable(p589_parser_oom_test tests/p589/parser_oom_test.c)
    target_link_libraries(p589_parser_oom_test PRIVATE newlang_semantic)
    target_link_options(p589_parser_oom_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p589_parser_oom.unit
        COMMAND p589_parser_oom_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/p589/names.nl")
    add_test(NAME p589_usize_addition.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2260/arithmetic_current.py" p589
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p589_public_probe>" "$<TARGET_FILE:p589_gate_test>"
        "$<TARGET_FILE:p534_semantic_gate>" "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p589" "${NEWLANG_SANITIZER}")
    add_executable(p596_public_probe tests/p596/public_probe.c)
    target_link_libraries(p596_public_probe PRIVATE newlang_semantic)
    add_executable(p596_gate_test tests/p596/gate_test.c)
    target_link_libraries(p596_gate_test PRIVATE newlang_checked_c_node newlang_semantic)
    add_executable(p596_parser_oom_test tests/p596/parser_oom_test.c)
    target_link_libraries(p596_parser_oom_test PRIVATE newlang_semantic)
    target_link_options(p596_parser_oom_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_executable(p596_proof_core_test tests/p596/proof_core_test.c)
    target_link_libraries(p596_proof_core_test PRIVATE newlang_semantic)
    add_test(NAME p596_shared_proof.unit
        COMMAND p596_proof_core_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/p596/literals.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p596/plus.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p596/zero.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p596/shared_sequence.nl")
    add_test(NAME p596_parser_oom.unit
        COMMAND p596_parser_oom_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/p596/names.nl")
    add_test(NAME p596_usize_subtraction.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2260/arithmetic_current.py" p596
        "${NEWLANG_BEFORE_GCC_GUARD}" "$<TARGET_FILE:p596_public_probe>" "$<TARGET_FILE:p596_gate_test>"
        "$<TARGET_FILE:p534_semantic_gate>" "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p596" "${NEWLANG_SANITIZER}")
    add_test(NAME c17_target_model.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p584/target_model_test.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" ${CMAKE_CURRENT_BINARY_DIR}/newlangc_p534-before-gcc-guard "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}" "${NEWLANG_SANITIZER}"
        "$<TARGET_FILE:u8_call_checked_probe>" "$<TARGET_FILE:p521_owned_probe>"
        "$<TARGET_FILE:p534_public_probe>" "$<TARGET_FILE:p541_public_probe>"
        "$<TARGET_FILE:node_join_proof_test>" "$<TARGET_FILE:five_checked_probe>")
    add_test(NAME bootstrap_retry.offline
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/bootstrap_retry_test.py")
    add_test(NAME artifacts.integrity COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/artifact_test.py")
    add_test(NAME oracle.adapter COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/oracle/adapter_test.py")
    add_test(NAME oracle.smoke COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/oracle/smoke.py"
        "$<TARGET_FILE:newlangc>")
    get_property(p0_tests DIRECTORY PROPERTY TESTS)
    set_tests_properties(${p0_tests} PROPERTIES TIMEOUT 90
        ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1;PYTHONHASHSEED=0;LC_ALL=C;ASAN_OPTIONS=detect_leaks=1:halt_on_error=1;UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1")
    set_tests_properties(p2338_other_length_rollback.unit PROPERTIES TIMEOUT 240)
    set_tests_properties(p2338_other_length_named_output.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p2412_scoped_array_rollback.unit
        p2412_scoped_sum_named_output.unit p2412_borrowed_match_rollback.unit
        p2412_borrowed_match_named_output.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p2397_closed_return_rollback.unit
        p2397_closed_return_named_output.unit p2397_caller_exit_rollback.unit
        p2397_closed-prefix_repair.integration p2397_caller-exit_repair.integration
        PROPERTIES TIMEOUT 180)
    set_tests_properties(p2404_copy_match_rollback.unit
        p2404_copy_match_named_output.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p2410_match_rollback.unit
        p2410_match_named_output.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p2421_allocation_sites.integration
        p2421_allocation_sites_rollback.unit
        p2421_allocation_sites_named_output.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p2422_join.integration p2422_join_rollback.unit
        p2422_join_named_output.unit p2422_helper.integration
        ${p2422_helper_rollback} PROPERTIES TIMEOUT 180)
    set_tests_properties(p2430_carried_proof.integration PROPERTIES TIMEOUT 600)
    set_tests_properties(p2430_carried_proof_rollback.unit
        p2430_carried_proof_named_output.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p2447_unknown_index.integration PROPERTIES TIMEOUT 400)
    set_tests_properties(p2429_allocations_forms.integration p2429_allocations_random.integration
        PROPERTIES TIMEOUT 300)
    set_tests_properties(p2455_exchange_forms.integration p2455_exchange_random.integration
        ${p2455_exchange_rollback} p2455_exchange_named_output.unit PROPERTIES TIMEOUT 300)
    set_tests_properties(p2463_linked_calls.integration
        p2463_transferred_owners.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2468_affine_sums.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2469_link_read_choices.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2479_carried_grants.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2476_reference_pointers.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2492_carried_ranges.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2492_span_parameters.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2492_span_relations.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2507_heap_arrays.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2507_heap_array_forms.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2491_copy_elements.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2514_c_library.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2531_call_c.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2554_proof_limit.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2545_linear_memory.unit PROPERTIES TIMEOUT 300 PROCESSORS 2)
    set_tests_properties(p2569_kept_fields.integration PROPERTIES TIMEOUT 240)
    set_tests_properties(p2557_packed.integration PROPERTIES TIMEOUT 300 PROCESSORS 2)
    set_tests_properties(p2557_compare.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    set_tests_properties(p2557_integers.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    set_tests_properties(p2557_messages.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2557_names.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2557_address.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    set_tests_properties(p2543_unused_types.integration PROPERTIES TIMEOUT 120)
    set_tests_properties(p2543_old_value.integration PROPERTIES TIMEOUT 240)
    set_tests_properties(p2543_operands.integration PROPERTIES TIMEOUT 120)
    set_tests_properties(p2543_quantity.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2476_specialized_programs.integration PROPERTIES
        TIMEOUT 240 PROCESSORS 2)
    set_tests_properties(p2476_pointer_loans.integration p2476_unchecked.integration
        p2476_same_owner.integration
        PROPERTIES TIMEOUT 180)
    set_tests_properties(p2524_checked_calls.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2506_field_reads.integration PROPERTIES TIMEOUT 180)
    foreach(part RANGE 5)
        set_tests_properties(p2506_loop_relations_${part}.integration PROPERTIES TIMEOUT 180)
    endforeach()
    set_tests_properties(p2506_loop_choices.integration PROPERTIES TIMEOUT 180)
    foreach(part RANGE 2)
        set_tests_properties(p2525_relations_${part}.integration PROPERTIES TIMEOUT 180)
    endforeach()
    foreach(part 0 1 places)
        set_tests_properties(p2533_owner_sums_${part}.integration PROPERTIES TIMEOUT 180)
    endforeach()
    foreach(part 0 1 2 errors)
        set_tests_properties(p2544_loop_returns_${part}.integration PROPERTIES TIMEOUT 180)
    endforeach()
    foreach(part 0 1 2 believed owners)
        set_tests_properties(p2555_written_returns_${part}.integration PROPERTIES TIMEOUT 180)
    endforeach()
    foreach(part 0 1 2 3 nested errors)
        set_tests_properties(p2556_element_refs_${part}.integration PROPERTIES TIMEOUT 180)
    endforeach()
    set_tests_properties(p2475_selected_link_writes.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2475_path_limits.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2493_ended_choices.integration PROPERTIES TIMEOUT 300)
    set_tests_properties(p2493_left_choices.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2493_skipped_arms.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2493_kept_relations.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2489_pattern_names.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2437_loop_places.integration PROPERTIES TIMEOUT 600)
    set_tests_properties(${p2437_loop_places_rollback}
        p2437_loop_places_named_output.unit PROPERTIES TIMEOUT 180)
    # CHECK walks a loop body until its facts are closed, for every fault.
    set_tests_properties(p2287_integer_iteration_rollback.unit
        p2287_multi_carry_rollback.unit p2287_multi_carry_named_output.unit
        p2297_loop_header_rollback.unit p2297_loop_candidate_chain_rollback.unit
        p2343_loan_scan_rollback.unit p2353_copy_break_rollback.unit
        p2377_read_rollback.unit p2377_read_named_output.unit
        p2377_write_named_output.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p2377_write_rollback.unit PROPERTIES TIMEOUT 240)
    set_tests_properties(p2297_loop_second_slot_rollback.unit
        p2297_loop_second_slot_named_output.unit
        p2363_array_write_loop_rollback.unit
        p2363_array_write_loop_named_output.unit
        PROPERTIES TIMEOUT 300)
    set_tests_properties(p2422_helper_named_output.unit PROPERTIES TIMEOUT 400)
    # Each runs up to four jobs at a time.
    set_tests_properties(p2422_join.integration p2422_helper.integration
        p2394_processing_in_loans.integration p2430_carried_proof.integration
        p2437_loop_places.integration
        PROPERTIES PROCESSORS 4)
    set_tests_properties(${p2394_sweeps} PROPERTIES TIMEOUT 180)
    set_tests_properties(p2394_processing_in_loans.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2349_copy_sum_iteration_rollback.unit
        p2349_copy_sum_iteration_named_output.unit PROPERTIES TIMEOUT 180)
    # The two-producer matrix compiles original and observed C at O0 and O2.
    set_tests_properties(p1945_two_widening_if.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p1951_selected_byte_helper.integration PROPERTIES TIMEOUT 180)
    # Original and observed C for both report forms at O0 and O2.
    set_tests_properties(p2019_retained_report.integration PROPERTIES TIMEOUT 180)
    # Compile both source-order matrices as original and observed C at O0/O2.
    set_tests_properties(p2021_live_octet_field_copy.integration PROPERTIES TIMEOUT 180)
    # The comparison matrix also runs the migrated usize joins under ASan.
    set_tests_properties(p2143_if_comparison.integration PROPERTIES TIMEOUT 240)
    # Give the exhaustive rollback sweeps room for ASan shard scheduling.
    set_tests_properties(p1773_sequential_writer_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1778_independent_writer_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1782_observed_mode_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1786_displaced_mode_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1790_mixed_field_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1794_snapshot_writer_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1798_normal_writer_completion_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1802_mixed_snapshot_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1806_completed_snapshot_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1810_distinct_registered_writers_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1814_saved_recovery_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1817_midpoint_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1822_saved_midpoint_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1825_routed_report_rollback.unit PROPERTIES TIMEOUT 360)
    set_tests_properties(p1829_saved_route_rollback.unit PROPERTIES TIMEOUT 180)
    set_tests_properties(p1829_saved_payload_rollback.unit PROPERTIES TIMEOUT 360)
    set_tests_properties(p1833_report_handoff_rollback.unit PROPERTIES TIMEOUT 360)
    set_tests_properties(p1833_report_delivery_rollback.unit PROPERTIES TIMEOUT 480)
    set_tests_properties(p1841_saved_handoff_rollback.unit PROPERTIES TIMEOUT 360)
    set_tests_properties(p1841_saved_delivery_rollback.unit PROPERTIES TIMEOUT 480)
    set_tests_properties(p1841_named_default_rollback.unit PROPERTIES TIMEOUT 480)
    set_tests_properties(p1841_report_status_rollback.unit PROPERTIES TIMEOUT 600)
    set_tests_properties(p1857_report_policy_rollback.unit PROPERTIES TIMEOUT 720)
    # Preserve every allocation/retry for the five-source Trial 8 cohort.
    # The mixed-width and disjoint-root rows extend the measured ASan sweep.
    set_tests_properties(p2175_all_return_caller_change_rollback.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2175_copy_product_metadata_rollback.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2175_mixed_return_rollback.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2175_mixed_scalar_rollback.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2175_all_return_scalar_rollback.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2175_two_normal_scalar_rollback.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2175_mixed_local_scalar_rollback.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2175_ordinary_if_edges.integration
        p2177_frozen_if_native.integration p2177_stdout_oom.unit
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2227_route7.integration PROPERTIES TIMEOUT 240)
    set_tests_properties(p2234_guarded_division.integration
        p2234_guarded_division_rollback.unit p2234_guarded_division_named_output.unit
        PROPERTIES TIMEOUT 240)
    set_tests_properties(p2271_assert_perturbation.integration
        p2271_assert_control_rollback.unit p2271_assert_control_named_output.unit
        p2271_assert_arithmetic.integration p2271_assert_bounded_normal_rollback.unit
        p2271_assert_bounded_normal_named_output.unit
        PROPERTIES TIMEOUT 240)
    set_tests_properties(p1756_delegated_policy_rollback.unit PROPERTIES TIMEOUT 180)
    # Full registration/invocation/named-output fault enumeration with host
    # ASan checks thousands of independent retries. Keep every location and
    # assertion; give only this finite cohort its measured sanitizer budget.
    foreach(profile 01-stutter-less 02-stutter-equality 11-prefix-current)
        set_tests_properties(p1123_${profile}_oom.unit PROPERTIES TIMEOUT 300)
    endforeach()
    foreach(profile 01-add-three 02-sub-three)
        # Same exhaustive retry/no-clobber protocol as the measured P1123
        # cohort above; only these new guarded-carry cohorts get this budget.
        set_tests_properties(p1133_${profile}_oom.unit PROPERTIES TIMEOUT 300)
    endforeach()
    foreach(profile 01-add-many 05-sub-many)
        set_tests_properties(p1139_${profile}_oom.unit PROPERTIES TIMEOUT 300)
    endforeach()
    # Apply after the global default: preserve all C247 OOM ordinals/retries.
    foreach(profile 04-all-one 05-all-two)
        set_tests_properties(p1188_${profile}_oom.unit PROPERTIES TIMEOUT 300)
    endforeach()
    # Likewise preserve the C254 cohorts' declared finite OOM budget after
    # the global 90-second default (measured ASan source01: 81.8 seconds).
    foreach(profile 01-field-before-after 02-field-deep-quantity)
        set_tests_properties(p1188_c254_${profile}_oom.unit PROPERTIES TIMEOUT 300)
    endforeach()
    foreach(profile 01-return-left 02-return-right 03-both-return 04-return-if)
        set_tests_properties(p1193_${profile}_oom.unit PROPERTIES TIMEOUT 300)
    endforeach()
    # Preserve the declared P1227 OOM timeout after the root default.
    set_tests_properties(p1227_oom.unit PROPERTIES TIMEOUT 300)
endif()

include(tests/p1335/CMakeLists.txt)

include(tests/p1339/CMakeLists.txt)

include(tests/p1343/CMakeLists.txt)

include(tests/p1347/CMakeLists.txt)

include(tests/p1351/CMakeLists.txt)

include(tests/p1355/CMakeLists.txt)
include(tests/p1359/CMakeLists.txt)

include(tests/p1364/CMakeLists.txt)
include(tests/p1368/CMakeLists.txt)
include(tests/p1372/CMakeLists.txt)

include(tests/p1375/CMakeLists.txt)

include(tests/p2443/CMakeLists.txt)

if(BUILD_TESTING)
    include(cmake/ctest-timeout-budgets.cmake)
endif()
