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

option(NEWLANG_REUSE_ANSWERS "OFF checks the body of a function again for every call of it" ON)
set(NEWLANG_SUMMARY_RETURN "needed" CACHE STRING
    "never, needed or always: when a definition is checked again with the bodies that it calls (#2596)")
set_property(CACHE NEWLANG_SUMMARY_RETURN PROPERTY STRINGS never needed always)
set(NEWLANG_SUMMARY_ENTRIES "needed" CACHE STRING
    "never, needed or always: when the entries and the C go by the summaries first (#2596)")
set_property(CACHE NEWLANG_SUMMARY_ENTRIES PROPERTY STRINGS never needed always)
option(NEWLANG_PREMISE_BREAKABLE "ON for a test only: NEWLANG_PREMISE_WITHOUT=n leaves out one record of the audit (#2596)" OFF)
set(NEWLANG_SANITIZER "none" CACHE STRING "none, address, or undefined")
set_property(CACHE NEWLANG_SANITIZER PROPERTY STRINGS none address undefined)
add_library(newlang_options INTERFACE)
target_compile_options(newlang_options INTERFACE
    -Wall -Wextra -Wpedantic -Werror)
target_compile_definitions(newlang_options INTERFACE
    NL_REUSE_ANSWERS=$<BOOL:${NEWLANG_REUSE_ANSWERS}>
    $<$<BOOL:${NEWLANG_PREMISE_BREAKABLE}>:NL_PREMISE_BREAKABLE>)
if(NOT NEWLANG_SUMMARY_RETURN MATCHES "^(never|needed|always)$")
    message(FATAL_ERROR "Unsupported NEWLANG_SUMMARY_RETURN=${NEWLANG_SUMMARY_RETURN}")
endif()
target_compile_definitions(newlang_options INTERFACE
    NL_SUMMARY_RETURN=RETURN_$<UPPER_CASE:${NEWLANG_SUMMARY_RETURN}>)
if(NOT NEWLANG_SUMMARY_ENTRIES MATCHES "^(never|needed|always)$")
    message(FATAL_ERROR "Unsupported NEWLANG_SUMMARY_ENTRIES=${NEWLANG_SUMMARY_ENTRIES}")
endif()
target_compile_definitions(newlang_options INTERFACE
    NL_SUMMARY_ENTRIES=ENTRIES_$<UPPER_CASE:$<IF:$<BOOL:$<TARGET_PROPERTY:NEWLANG_SUMMARY_ENTRIES>>,$<TARGET_PROPERTY:NEWLANG_SUMMARY_ENTRIES>,${NEWLANG_SUMMARY_ENTRIES}>>)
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
add_library(newlang_semantic STATIC src/copy_body.c src/array.c src/integer_guard.c src/usize_addition.c src/semantic.c src/same_continuation.c src/value_lists.c src/frozen_copy.c src/linear_facts.c src/semantic_check.c src/h_origin_internal.c src/recursive_type.c src/allocated_node.c src/fixed_field.c src/sum.c src/raw_storage.c src/function_body.c src/typed_owner.c src/control.c)
target_link_libraries(newlang_semantic PUBLIC newlang_checked newlang_diagnostic newlang_parser)
add_library(newlang_diagnose STATIC src/diagnose.c src/diagnose_syntax.c src/diagnose_proof.c)
target_link_libraries(newlang_diagnose PUBLIC newlang_semantic newlang_parser)
add_library(newlang_checked_c_node INTERFACE)
# With this, a program that has main.c needs no other library.
target_link_libraries(newlang_checked_c_node INTERFACE newlang_diagnose newlang_semantic)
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
    foreach(target newlangc)
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${target}-before-gcc-guard"
            CONTENT "#!/bin/sh
exec '${Python3_EXECUTABLE}' '${CMAKE_CURRENT_SOURCE_DIR}/tests/p2443/before_guard.py' '$<TARGET_FILE:${target}>' \"$@\"
" FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ WORLD_READ)
    endforeach()
    # A test that takes more than 45 s under ASan runs there as several, each on
    # every parts-th case (tests/support/parts.py and parts.h). The first one
    # keeps the name. All limits and every case stay (#2676).
    function(newlang_add_parts parts name)
        if(NOT NEWLANG_SANITIZER STREQUAL "address")
            set(parts 1)
        endif()
        string(REGEX MATCH "^(.*)(\\.[a-z]+)$" whole "${name}")
        set(stem "${CMAKE_MATCH_1}")
        set(kind "${CMAKE_MATCH_2}")
        add_test(NAME "${name}" ${ARGN})
        if(parts EQUAL 1)
            return()
        endif()
        set_property(TEST "${name}" PROPERTY ENVIRONMENT_MODIFICATION
                "NEWLANG_TEST_PART=set:0/${parts}")
        math(EXPR last "${parts} - 1")
        foreach(index RANGE 1 ${last})
            set(other "${stem}_part${index}${kind}")
            add_test(NAME "${other}" ${ARGN})
            set_property(TEST "${other}" PROPERTY ENVIRONMENT_MODIFICATION
                "NEWLANG_TEST_PART=set:${index}/${parts}")
            set_property(GLOBAL APPEND PROPERTY NEWLANG_PARTS "${other}=${name}")
        endforeach()
    endfunction()
    # The limits are set after the tests. Each part has those of the first one.
    function(newlang_limit_parts)
        get_property(pairs GLOBAL PROPERTY NEWLANG_PARTS)
        foreach(pair IN LISTS pairs)
            string(REPLACE "=" ";" pair "${pair}")
            list(GET pair 0 other)
            list(GET pair 1 name)
            foreach(limit TIMEOUT PROCESSORS RUN_SERIAL)
                get_property(known TEST "${name}" PROPERTY ${limit} SET)
                if(known)
                    get_property(value TEST "${name}" PROPERTY ${limit})
                    set_property(TEST "${other}" PROPERTY ${limit} "${value}")
                endif()
            endforeach()
        endforeach()
    endfunction()
    cmake_language(DEFER CALL newlang_limit_parts)
    include(tests/p1507/CMakeLists.txt)
    include(tests/p1638/CMakeLists.txt)
    include(tests/p1643/CMakeLists.txt)
    include(tests/p1645/CMakeLists.txt)
    include(tests/p1654/CMakeLists.txt)
    include(tests/p1492/CMakeLists.txt)
    include(tests/p1722/CMakeLists.txt)
    include(tests/p1726/CMakeLists.txt)
    include(tests/p1734/CMakeLists.txt)
    include(tests/p1499/CMakeLists.txt)
    include(tests/p1208/CMakeLists.txt)
    include(tests/p1291/CMakeLists.txt)
    include(tests/p1304/CMakeLists.txt)
    include(tests/p1318/CMakeLists.txt)
    include(tests/p1323/CMakeLists.txt)
    include(tests/p1326/CMakeLists.txt)
    include(tests/p1329/CMakeLists.txt)
    include(tests/p1332/CMakeLists.txt)
    include(tests/p1387/CMakeLists.txt)
    include(tests/p1393/CMakeLists.txt)
    include(tests/p1412/CMakeLists.txt)
    include(tests/p1446/CMakeLists.txt)
    # P930 diagnostic-only wrappers: production libraries/CLI remain unchanged.
    add_test(NAME p930_ordinary_cli.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p930/cli.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p930")
    # SPECULATIVE PR533 opt-in: default compiler/parser stay OFF. Test-only
    # rebuild of the SAME parser exercises Production semantics/owned/C17.
    add_test(NAME p2150_product_formal.integration COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2150/run.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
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
    newlang_add_parts(4 p2175_all_return_caller_change_rollback.unit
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
    newlang_add_parts(3 p2175_mixed_return_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-unit.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-distinct-types.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-unchanged-edges.nl")
    newlang_add_parts(2 p2175_mixed_scalar_rollback.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/rollback.py"
        "$<TARGET_FILE:p2119_owned>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-scalar-comparison.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2175/mixed-scalar-families.nl")
    newlang_add_parts(2 p2175_all_return_scalar_rollback.unit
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
    newlang_add_parts(3 p2175_ordinary_if_edges.integration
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
        -Wl,--wrap=nl_semantic_check_expression -Wl,--wrap=nl_checked_destroy)
    add_test(NAME p2186_entry_evidence.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/entry_gate.py"
        "$<TARGET_FILE:p2186_entry_gate>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/entry.nl")
    add_test(NAME p2186_ordinary_control.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2186/ordinary.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p2119_owned tests/p2119/owned.c)
    target_link_libraries(p2119_owned PRIVATE newlang_semantic)
    target_link_options(p2119_owned PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p2119_nominal_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2119/reading.nl")
    add_test(NAME p2119_nominal_whole_copy.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2119/run.py" "$<TARGET_FILE:newlangc>"
        "$<TARGET_FILE:p2119_owned>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2127_nominal_usize_rollback.unit COMMAND p2119_owned rollback
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2127/mixed.nl")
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
    # Reuse the M5 integrity/allocator-injection suite on the new P-owned
    # statement callers, without duplicating its world/replay/OOM machinery.
    add_executable(p791_parser_oom tests/p791/parser_oom.c)
    target_link_libraries(p791_parser_oom PRIVATE newlang_parser newlang_semantic newlang_checked_c_node)
    target_link_options(p791_parser_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p791_parser_oom.unit COMMAND p791_parser_oom "${CMAKE_CURRENT_SOURCE_DIR}/tests/p791/sources/two.nl")

    add_test(NAME p634_historical_hash.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p634/history/verify.py")
    add_executable(p633_origin_gate tests/p633/origin_gate.c)
    target_link_libraries(p633_origin_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p633_equal_world_origin.unit COMMAND p633_origin_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/same_value_local.nl")
    add_test(NAME p633_unequal_world_origin.unit COMMAND p633_origin_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p630/both_false.nl")

    add_test(NAME p605_mutant_phase.unit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p605/phase_test.py"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p603/integration_test.py")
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
    add_executable(p504_equality_test "${CMAKE_CURRENT_BINARY_DIR}/p1117-current/p504_current_integer.c")
    target_include_directories(p504_equality_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/p504")
    target_link_libraries(p504_equality_test PRIVATE newlang_semantic)
    target_link_options(p504_equality_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser values rollback oom)
        add_test(NAME p504_equality_${group}.unit COMMAND p504_equality_test ${group})
    endforeach()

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

    add_executable(p694_fault_test tests/p694/fault_test.c)
    target_link_libraries(p694_fault_test PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p694_fault_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_diagnostic_render
        -Wl,--wrap=mkstemp -Wl,--wrap=fdopen -Wl,--wrap=fflush -Wl,--wrap=fclose -Wl,--wrap=rename)
    add_test(NAME p694_named_output.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p694/native.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p694_fault_test>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p694")

    add_test(NAME p688_export.integration COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p688/export.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")

    add_executable(p685_public_probe tests/p685/public_probe.c)
    target_include_directories(p685_public_probe PRIVATE tests/support)
    target_link_libraries(p685_public_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME p685_zero_formal_u8.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p685/native.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p685_public_probe>"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p685")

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
    add_executable(p2567_seal_oom tests/p2567/seal_oom.c)
    target_include_directories(p2567_seal_oom PRIVATE src)
    target_link_libraries(p2567_seal_oom PRIVATE newlang_semantic newlang_parser)
    target_link_options(p2567_seal_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc
        -Wl,--wrap=nl_sem_clone -Wl,--wrap=nl_h_custody_seal_result)
    add_test(NAME p2567_seal_oom.unit COMMAND p2567_seal_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/specialized/owner.nl")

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
    foreach(group exits header owner origins failure integration)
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
    add_test(NAME p2073_usize_comparisons.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2073/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    newlang_add_parts(2 p2143_if_comparison.integration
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
    add_test(NAME p1933_caller_if_unit_copy.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1933/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" --local)
    add_test(NAME p1940_caller_if_scalar_copy.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1940/run.py"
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
    add_test(NAME p1997_typed_readonly_consumers.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1997/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2026_direct_octet_operands.integration
        COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2026/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p817_cli_boundaries.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p817/cli.py" "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}" trial9 "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_executable(p965_ownership tests/p965/ownership.c)
    target_include_directories(p965_ownership PRIVATE tests/support)
    target_link_libraries(p965_ownership PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p965_ownership PRIVATE -Wl,--wrap=free)
    add_executable(p965_oom tests/p965/oom.c)
    target_include_directories(p965_oom PRIVATE tests/support)
    target_link_libraries(p965_oom PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p965_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=nl_h_custody_attach -Wl,--wrap=nl_h_custody_reserve)
    foreach(source t_only plain loop four_field lexical)
        add_test(NAME p965_${source}_ownership.unit COMMAND p965_ownership
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/${source}.nl")
        add_test(NAME p965_${source}_oom.unit COMMAND p965_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/${source}.nl" CHECK)
        add_test(NAME p965_${source}_definition_oom.unit COMMAND p965_oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p965/sources/${source}.nl" definition)
    endforeach()
    add_test(NAME p1133_guard_bounds.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1133/bounds/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_BINARY_DIR}/p1133-bounds")

    include(tests/p1203/CMakeLists.txt)

    # Reuse the unchanged P-owned allocator/rollback/named-output machinery.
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
    add_test(NAME p1092_bound_oom.unit COMMAND p1092_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1092/sources/02_bound_index1.nl"
        1 181 46 229)
    add_test(NAME p1092_inline_oom.unit COMMAND p1092_oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1092/sources/03_inline_index0.nl"
        0 93 167 12)
    add_test(NAME p1092_source_boundaries.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2155/p1092_current.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}")
    add_executable(p752_driver_test tests/p752/driver_test.c)
    target_link_libraries(p752_driver_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p752_driver_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
    add_test(NAME p752_driver_oom.unit COMMAND p752_driver_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p752/sources/order_h_t.nl")
    add_executable(avs_test tests/unit/avs_test.c)
    target_link_libraries(avs_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(avs_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser evidence rejection ownership failures)
        add_test(NAME avs_${group}.unit COMMAND avs_test ${group})
    endforeach()
    add_executable(u8_literal_test tests/unit/u8_literal_test.c)
    add_executable(p497_literal_test tests/p497/literal_test.c)
    target_link_libraries(p497_literal_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(p497_literal_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser values body failures)
        add_test(NAME p497_usize_${group}.unit COMMAND p497_literal_test ${group})
    endforeach()

    add_executable(fixed_field_test tests/unit/fixed_field_test.c)
    add_test(NAME allocated_node_source.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/allocated_node_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/allocated_node_semantic.nl")
    add_test(NAME heap_link_failures.unit COMMAND allocated_node_test failures
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/heap_link_semantic.nl")
    add_executable(heap_link_test tests/unit/heap_link_test.c)
    target_link_libraries(heap_link_test PRIVATE newlang_checked_c_node newlang_parser)
    add_test(NAME heap_link_evidence.unit COMMAND heap_link_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/heap_link_semantic.nl")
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
    add_executable(p733_driver_test tests/p733/driver_test.c)
    target_link_libraries(p733_driver_test PRIVATE newlang_semantic newlang_parser newlang_checked_c_node)
    target_link_options(p733_driver_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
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
    add_test(NAME p2199_owner_rejection_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-JOIN.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-EXIT.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-RAW-inner-scope.nl"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2199/fixtures/NEG-REUSE.nl")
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
    foreach(case IN ITEMS bound-0 bound-1)
        add_test(NAME p2208_writer_result_${case}_oom.unit COMMAND p733_driver_test oom
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2208/${case}.nl")
    endforeach()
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
    newlang_add_parts(2 p2227_route7.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2227/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2227_observe>
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2227_direct_bound_oom.unit COMMAND p733_driver_test oom
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2208/replace-bound-control.nl")
    add_test(NAME p2227_u16_namespace_rollback.unit COMMAND p733_driver_test reject
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2227/unused-u16-collision.nl")
    set(p2234_serial "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2234/serial_rate_guard.pank")
    newlang_add_parts(2 p2234_guarded_division_rollback.unit COMMAND p2119_owned rollback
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
    newlang_add_parts(3 p2271_assert_perturbation.integration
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
    add_test(NAME p2287_integer_iteration_rollback.unit COMMAND p2119_owned rollback
        "${p2287_loop}")
    add_test(NAME p2287_integer_iteration_named_output.unit COMMAND p694_fault_test
        "${p2287_loop}" "${CMAKE_CURRENT_BINARY_DIR}/p2287-integer-iteration-output.c")
    set(p2287_multi_loop "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2287/multi-carry.pank")
    add_test(NAME p2287_multi_carry_rollback.unit COMMAND p2119_owned rollback
        "${p2287_multi_loop}")
    add_test(NAME p2287_multi_carry_named_output.unit COMMAND p694_fault_test
        "${p2287_multi_loop}" "${CMAKE_CURRENT_BINARY_DIR}/p2287-multi-carry-output.c")
    newlang_add_parts(2 p2290_integer_conversions.integration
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
    add_test(NAME p2320_option_values.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2320/run.py"
        $<TARGET_FILE:newlangc> $<TARGET_FILE:p2324_sum_probe>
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
    set(p2404_match_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2404/two-normal-match.nl")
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
    newlang_add_parts(4 p2421_allocation_sites.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2421/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2421_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2421/borrowed-arm.nl")
    add_test(NAME p2421_allocation_sites_rollback.unit COMMAND p2119_owned rollback
        "${p2421_input}")
    add_test(NAME p2421_allocation_sites_named_output.unit COMMAND p694_fault_test
        "${p2421_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2421-sites.c" resource)
    newlang_add_parts(2 p2422_join.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2422/join.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2422_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2422/join.nl")
    add_test(NAME p2422_join_rollback.unit COMMAND p2119_owned rollback "${p2422_input}")
    add_test(NAME p2422_join_named_output.unit COMMAND p694_fault_test
        "${p2422_input}" "${CMAKE_CURRENT_BINARY_DIR}/p2422-join.c" resource)
    newlang_add_parts(2 p2422_helper.integration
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
    newlang_add_parts(4 p2430_carried_proof.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2430/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set(p2430_input "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2430/carry.nl")
    newlang_add_parts(4 p2430_carried_proof_rollback.unit COMMAND p2119_owned rollback "${p2430_input}")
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
    newlang_add_parts(3 p2492_span_relations.integration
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
    foreach(part 0 1 2 3)
        add_test(NAME p2557_packed_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/packed.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    add_test(NAME p2557_compare.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/compare.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_places.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/places.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_ending.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/ending.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_owner_continue.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/owner_continue.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2657_guards.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2657/guards.py"
        "$<TARGET_FILE:newlangc>")
    foreach(p2688_part RANGE 1)
        add_test(NAME p2688_heap_loops_${p2688_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2688/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2688_part} 2)
        add_test(NAME p2689_nested_loops_${p2688_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2689/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2688_part} 2)
    endforeach()
    add_test(NAME p2657_rights.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2657/rights.py"
        "$<TARGET_FILE:newlangc>")
    foreach(p2657_part RANGE 3)
        add_test(NAME p2657_selected_${p2657_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2657/selected.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2657_part} 4)
        add_test(NAME p2657_edges_${p2657_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2657/edges.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2657_part} 4)
        add_test(NAME p2657_loops_${p2657_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2657/loops.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" ${p2657_part} 4)
    endforeach()
    add_test(NAME p2657_shared.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2657/shared.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_holding.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/holding.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    foreach(entries never always)
        add_executable(newlangc_entries_${entries} src/main.c)
        set_target_properties(newlangc_entries_${entries} PROPERTIES
            NEWLANG_SUMMARY_ENTRIES ${entries})
        target_link_libraries(newlangc_entries_${entries} PRIVATE
            newlang_checked_c_node newlang_semantic newlang_diagnostic)
    endforeach()
    newlang_add_parts(2 p2557_unchecked.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/unchecked.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        "$<TARGET_FILE:newlangc_entries_never>" "$<TARGET_FILE:newlangc_entries_always>")
    add_test(NAME p2557_integers.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/integers.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_messages.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/messages.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2557_after_calls.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/after_calls.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2557_names.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/names.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2567_calls.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/calls.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2567_values.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/values.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2567_reuse.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/reuse.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2567_order.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/order.py"
        "$<TARGET_FILE:newlangc>")
    foreach(p2567_part levels pairs-1 pairs-2 notes)
        set(parts 1)
        if(p2567_part MATCHES "pairs")
            set(parts 5)
        endif()
        newlang_add_parts(${parts} p2567_deep_${p2567_part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/deep.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" ${p2567_part})
    endforeach()
    add_test(NAME p2557_leaves.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/leaves.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_address.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/address.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_ordinary.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/ordinary.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2557_exchange.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/exchange.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    newlang_add_parts(7 p2557_recursion.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/recursion.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2567_facts.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/facts.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    newlang_add_parts(3 p2590_relations.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2590/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2677_assurance.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2677/assurance.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2677_c_map.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2677/c_map.py"
        "$<TARGET_FILE:newlangc>")
    # Names of types that a link can use before their members are known.
    add_executable(recursive_type_test tests/unit/recursive_type_test.c)
    target_link_libraries(recursive_type_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(recursive_type_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group parser identity source cycle negatives failures)
        add_test(NAME recursive_type_${group}.unit COMMAND recursive_type_test ${group})
    endforeach()
    add_executable(node_link_test tests/unit/node_link_test.c)
    target_link_libraries(node_link_test PRIVATE newlang_semantic newlang_parser)
    target_link_options(node_link_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
    foreach(group evidence transitions dependencies negatives liveness resource failures)
        add_test(NAME node_link_${group}.unit COMMAND node_link_test ${group}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_link_semantic.nl")
    endforeach()
    add_executable(node_initial_test tests/unit/node_initial_test.c)
    target_link_libraries(node_initial_test PRIVATE newlang_checked_c_node)
    add_test(NAME node_initial_native.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/node_initial_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:node_initial_test>"
        "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${NEWLANG_SANITIZER}")
    add_executable(heap_link_support_test tests/unit/heap_link_support_test.c)
    target_link_libraries(heap_link_support_test PRIVATE newlang_semantic newlang_parser)
    add_test(NAME heap_link_supporting_claims.unit COMMAND heap_link_support_test)
    add_executable(p636_index_gate tests/p636/index_gate.c)
    target_link_libraries(p636_index_gate PRIVATE newlang_checked_c_node newlang_semantic)
    add_test(NAME p636_plain_source_indices.unit COMMAND p636_index_gate)
    add_test(NAME p636_local_arm_indices.unit COMMAND p636_index_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p630/then_true.nl")
    add_test(NAME p636_equal_arm_indices.unit COMMAND p636_index_gate
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p631/same_value_local.nl")
    foreach(number 589 596)
        add_executable(p${number}_parser_oom_test tests/p${number}/parser_oom_test.c)
        target_link_libraries(p${number}_parser_oom_test PRIVATE newlang_semantic)
        target_link_options(p${number}_parser_oom_test PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
        add_test(NAME p${number}_parser_oom.unit
            COMMAND p${number}_parser_oom_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/p${number}/names.nl")
    endforeach()
    add_executable(p2476_release_region tests/p2476/release_region.c)
    target_link_libraries(p2476_release_region PRIVATE newlang_checked_c_node newlang_semantic)
    target_link_options(p2476_release_region PRIVATE -Wl,--wrap=nl_raw_apply)
    add_test(NAME p2476_release_region.unit COMMAND p2476_release_region
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/two_releases.nl")
    add_test(NAME c17_target_model.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p584/target_model_test.py"
        "${NEWLANG_BEFORE_GCC_GUARD}" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}" "${NEWLANG_SANITIZER}")
    # Each of the four takes a part of the programs, in every build.
    foreach(part RANGE 3)
        add_test(NAME p2596_kept_${part}.integration COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/kept.py" "$<TARGET_FILE:newlangc>"
            "$<TARGET_FILE:p2119_owned>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
        set_tests_properties(p2596_kept_${part}.integration PROPERTIES PROCESSORS 2
            TIMEOUT 300 ENVIRONMENT_MODIFICATION "NEWLANG_TEST_PART=set:${part}/4")
    endforeach()
    add_test(NAME p2596_ordinary.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/ordinary.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p694_fault_test>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2596_given_ptr.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/given_ptr.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2596_element_results.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/element_results.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2701_accepted_is_emitted.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2701/accepted_is_emitted.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2701_advice_keeps_order.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2701/advice_keeps_order.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2701_joined_links.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2701/joined_links.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2596_audit.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/audit.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2596_premises.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/premises.py"
        "$<TARGET_FILE:newlangc>")
    if(NEWLANG_SANITIZER STREQUAL "none")
        foreach(part RANGE 3)
            add_test(NAME p2596_audit_inputs_${part}.integration
                COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/audit_inputs.py"
                "$<TARGET_FILE:newlangc>" ${part} 4 1000)
        endforeach()
        add_test(NAME p2596_effects_wide.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/effects.py"
            "$<TARGET_FILE:newlangc>" wide)
    endif()
    add_test(NAME p2596_told.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/told.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2596_effects.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/effects.py"
        "$<TARGET_FILE:newlangc>")
    set(owner_summary_variants)
    if(NEWLANG_SANITIZER STREQUAL "none")
        # The same compiler, except for the way that the entries go first.
        foreach(first never always)
            add_executable(newlangc_first_${first} src/main.c "${NEWLANG_IDENTITY_HEADER}")
            target_include_directories(newlangc_first_${first} PRIVATE
                $<TARGET_PROPERTY:newlangc,INCLUDE_DIRECTORIES>)
            target_compile_definitions(newlangc_first_${first} PRIVATE NEWLANG_HAVE_SOURCE_IDENTITY)
            target_compile_options(newlangc_first_${first} PRIVATE
                -UNL_SUMMARY_ENTRIES -DNL_SUMMARY_ENTRIES=ENTRIES_$<UPPER_CASE:${first}>)
            target_link_libraries(newlangc_first_${first} PRIVATE $<TARGET_PROPERTY:newlangc,LINK_LIBRARIES>)
        endforeach()
        add_test(NAME p2596_ways.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/ways.py"
            "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:newlangc_first_never>"
            "$<TARGET_FILE:newlangc_first_always>")
        set(owner_summary_variants "$<TARGET_FILE:newlangc_first_never>"
            "$<TARGET_FILE:newlangc_first_always>")
    endif()
    add_test(NAME p2596_shown.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/shown.py"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "$<TARGET_FILE:newlangc>" ${owner_summary_variants})
    add_test(NAME p2596_exchange.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/exchange.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        ${owner_summary_variants})
    add_test(NAME p2596_owner_result.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/owner_result.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}"
        ${owner_summary_variants})
    add_test(NAME p2596_origins.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/origins.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2596_lengths.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/lengths.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2596_entries.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/entries.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    if(NEWLANG_SUMMARY_RETURN STREQUAL "needed")
        add_test(NAME p2596_s30_proof_route.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2596/s30.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    endif()
    add_test(NAME p2567_branches.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/branches.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2567_variants.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/variants.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2567_long.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2567/long.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2545_linear_answers.unit
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2545/run.py"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2543_unused_types.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/unused.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    newlang_add_parts(3 p2543_old_value.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/old_value.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2543_operands.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/operands.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2543_quantity.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2543/quantity.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    newlang_add_parts(3 p2476_specialized_programs.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/specialized/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_pointer_loans.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/specialized/loans.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_same_owner.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/same_owner.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2476_assume.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2476/assume.py"
        $<TARGET_FILE:newlangc>)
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
        newlang_add_parts(2 p2525_relations_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2525/relations.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 places)
        set(parts 4)
        if(part STREQUAL "places")
            set(parts 1)
        endif()
        newlang_add_parts(${parts} p2533_owner_sums_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2533/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 2 errors)
        add_test(NAME p2544_loop_returns_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2544/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 2 believed owners)
        set(parts 2)
        if(part STREQUAL "believed")
            set(parts 5)
        endif()
        newlang_add_parts(${parts} p2555_written_returns_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2555/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    foreach(part 0 1 2 3 nested errors)
        set(parts 1)
        if(part STREQUAL "nested")
            set(parts 3)
        endif()
        newlang_add_parts(${parts} p2556_element_refs_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2556/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
    add_test(NAME p2560_operators.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2560/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2584_spelling.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2584/spelling.py"
        "$<TARGET_FILE:newlangc>")
    foreach(part received unentered)
        add_test(NAME p2676_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2676/owners.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${part}")
    endforeach()
    newlang_add_parts(3 p2670_rotate.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2670/rotate.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2670_same_contents.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2670/same_contents.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2693_number_beside_owner.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2693/run.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    add_test(NAME p2663_operator_advice.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2663/advice.py"
        "$<TARGET_FILE:newlangc>")
    add_test(NAME p2662_first_use.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2662/first_use.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2662_owner_payload.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2662/owner_payload.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2662_pointer_payload.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2662/pointer_payload.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME p2584_more_findings.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2584/run.py"
            "$<TARGET_FILE:newlangc>")
    add_test(NAME p2557_published_examples.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2557/published_examples.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}"
            "${CMAKE_CURRENT_SOURCE_DIR}/docs/reference/NewLang_v0_spec.md")
    foreach(part right wrong 0 1)
        add_test(NAME p2576_raw_bytes_${part}.integration
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2576/run.py"
            "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}" "${part}")
    endforeach()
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
    newlang_add_parts(3 p2475_path_limits.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2475/limits.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    newlang_add_parts(2 p2493_ended_choices.integration
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/p2493/run.py" repeated
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    newlang_add_parts(2 p2493_left_choices.integration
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

    add_executable(two_heap_checked_probe tests/integration/two_heap_checked_probe.c)
    target_link_libraries(two_heap_checked_probe PRIVATE newlang_semantic newlang_parser)
    add_test(NAME two_heap_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/two_heap_native_test.py"
        "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:two_heap_checked_probe>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl" "${NEWLANG_SANITIZER}")
    add_executable(two_heap_test tests/unit/two_heap_test.c)
    target_link_libraries(two_heap_test PRIVATE newlang_checked_c_node newlang_parser)
    add_test(NAME two_heap_fields.unit COMMAND two_heap_test
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl")
    add_test(NAME two_heap_failures.unit COMMAND allocated_node_test failures
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/two_heap_semantic.nl")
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
    add_test(NAME node_link_source.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/node_link_source_test.py"
        "$<TARGET_FILE:newlangc>"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/node_link_semantic.nl"
        "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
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
    add_test(NAME north_star_v1_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/checked_c_v1_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
    add_test(NAME north_star_v0_checked_c.integration
        COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/checked_c_v0_test.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}")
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
    set_tests_properties(p2545_linear_answers.unit PROPERTIES TIMEOUT 300 PROCESSORS 2)
    set_tests_properties(p2567_facts.integration PROPERTIES TIMEOUT 240 PROCESSORS 2)
    set_tests_properties(p2590_relations.integration PROPERTIES TIMEOUT 240 PROCESSORS 2)
    # A program that reaches the limit once takes 1 s, and 9 s under ASan.
    set_tests_properties(p2567_deep_levels.integration p2567_deep_pairs-1.integration
        p2567_deep_pairs-2.integration p2567_deep_notes.integration PROPERTIES TIMEOUT 300)
    set_tests_properties(p2569_kept_fields.integration PROPERTIES TIMEOUT 240)
    foreach(part 0 1 2 3)
        set_tests_properties(p2557_packed_${part}.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    endforeach()
    set_tests_properties(p2557_compare.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    set_tests_properties(p2557_integers.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    set_tests_properties(p2557_messages.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2557_recursion.integration PROPERTIES TIMEOUT 300 PROCESSORS 2)
    set_tests_properties(p2557_names.integration PROPERTIES TIMEOUT 180)
    set_tests_properties(p2557_address.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    set_tests_properties(p2557_ordinary.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
    set_tests_properties(p2557_exchange.integration PROPERTIES TIMEOUT 180 PROCESSORS 2)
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
    if(NEWLANG_SANITIZER STREQUAL "none")
        foreach(part RANGE 3)
            set_tests_properties(p2596_audit_inputs_${part}.integration PROPERTIES PROCESSORS 2)
        endforeach()
        set_tests_properties(p2596_effects_wide.integration p2596_ways.integration PROPERTIES PROCESSORS 2)
    endif()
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
    foreach(part right wrong 0 1)
        set_tests_properties(p2576_raw_bytes_${part}.integration PROPERTIES TIMEOUT 180)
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
    # Original and observed C for both report forms at O0 and O2.
    # Compile both source-order matrices as original and observed C at O0/O2.
    # The comparison matrix also runs the migrated usize joins under ASan.
    set_tests_properties(p2143_if_comparison.integration PROPERTIES TIMEOUT 240)
    # Give the exhaustive rollback sweeps room for ASan shard scheduling.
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
    set_tests_properties(
        p2175_ordinary_if_edges.integration
        p2177_frozen_if_native.integration
        PROPERTIES TIMEOUT 480)
    set_tests_properties(p2227_route7.integration PROPERTIES TIMEOUT 240)
    set_tests_properties(
        p2234_guarded_division_rollback.unit p2234_guarded_division_named_output.unit
        PROPERTIES TIMEOUT 240)
    set_tests_properties(p2271_assert_perturbation.integration
        p2271_assert_control_rollback.unit p2271_assert_control_named_output.unit
        p2271_assert_arithmetic.integration p2271_assert_bounded_normal_rollback.unit
        p2271_assert_bounded_normal_named_output.unit
        PROPERTIES TIMEOUT 240)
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
