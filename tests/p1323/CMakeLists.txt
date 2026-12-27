add_executable(p1323_cli_oom tests/p1323/cli_oom.c)
target_include_directories(p1323_cli_oom PRIVATE src)
target_compile_options(p1323_cli_oom PRIVATE -UNDEBUG)
target_link_libraries(p1323_cli_oom PRIVATE newlang_checked_c_node)
target_link_options(p1323_cli_oom PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc
    -Wl,--wrap=realloc -Wl,--wrap=fflush)
add_test(NAME p1323_negative_oom.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1323/negative.py"
    "$<TARGET_FILE:newlangc>" "$<TARGET_FILE:p1323_cli_oom>"
    "${CMAKE_CURRENT_BINARY_DIR}/p1323-negative")
add_test(NAME p1323_native.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1323/native.py" "$<TARGET_FILE:newlangc>"
    "${CMAKE_C_COMPILER}" "${CMAKE_CURRENT_BINARY_DIR}/p1323-native")
set_tests_properties(    p1323_negative_oom.integration p1323_native.integration PROPERTIES TIMEOUT 180)
