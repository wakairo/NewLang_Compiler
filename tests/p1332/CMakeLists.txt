add_executable(p1332_cli_oom tests/p1332/cli_oom.c)
foreach(target p1332_cli_oom)
    target_include_directories(${target} PRIVATE src)
    target_compile_options(${target} PRIVATE -UNDEBUG)
    target_link_libraries(${target} PRIVATE newlang_checked_c_node)
    target_link_options(${target} PRIVATE
        -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
endforeach()
target_link_options(p1332_cli_oom PRIVATE -Wl,--wrap=fflush)
add_test(NAME p1332_negative_cli_oom.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1332/negative.py" "$<TARGET_FILE:newlangc>"
    "$<TARGET_FILE:p1332_cli_oom>" "${CMAKE_CURRENT_BINARY_DIR}/p1332-negative")
set_tests_properties(
    p1332_negative_cli_oom.integration PROPERTIES TIMEOUT 180)
