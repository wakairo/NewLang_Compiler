add_test(NAME p1355_negative_cli_oom.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1359/failure-current.py" "$<TARGET_FILE:newlangc>"
    "$<TARGET_FILE:p1332_cli_oom>" "${CMAKE_CURRENT_BINARY_DIR}/p1355-negative" p1355)
set_tests_properties( p1355_negative_cli_oom.integration
    PROPERTIES TIMEOUT 180)

