add_test(NAME p1375_negative_cli_oom.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1375/failure.py" "$<TARGET_FILE:newlangc>"
    "$<TARGET_FILE:p1332_cli_oom>" "${CMAKE_CURRENT_BINARY_DIR}/p1375-negative" p1375)
set_tests_properties( p1375_negative_cli_oom.integration PROPERTIES TIMEOUT 180)
