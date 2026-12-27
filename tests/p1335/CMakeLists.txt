add_executable(p1335_negative tests/p1335/negative.c)
target_include_directories(p1335_negative PRIVATE src)
target_compile_options(p1335_negative PRIVATE -UNDEBUG)
target_link_libraries(p1335_negative PRIVATE newlang_semantic newlang_parser)
add_test(NAME p1335_semantic_negative.unit COMMAND p1335_negative
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1329/N-type.nl"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1329/N-ended-ref.nl")
add_test(NAME p1335_negative_cli_oom.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1335/negative.py" "$<TARGET_FILE:newlangc>"
    "$<TARGET_FILE:p1332_cli_oom>" "${CMAKE_CURRENT_BINARY_DIR}/p1335-negative")
set_tests_properties(p1335_semantic_negative.unit p1335_negative_cli_oom.integration
    PROPERTIES TIMEOUT 180)
