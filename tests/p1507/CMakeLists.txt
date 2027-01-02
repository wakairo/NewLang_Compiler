add_test(NAME p1507_named_no_clobber.integration
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1507/cli.py"
    "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1507"
    "${CMAKE_CURRENT_BINARY_DIR}/p1507-named")
