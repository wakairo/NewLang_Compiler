add_test(NAME p1372_negative_cli_oom.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1372/failure.py" "$<TARGET_FILE:newlangc>"
    "$<TARGET_FILE:p1332_cli_oom>" "${CMAKE_CURRENT_BINARY_DIR}/p1372-negative" p1372)
set_tests_properties( p1372_negative_cli_oom.integration PROPERTIES TIMEOUT 180)
