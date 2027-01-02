

add_test(NAME p1643_scope.unit COMMAND "${Python3_EXECUTABLE}" -B
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1643/scope.py"
    "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_BINARY_DIR}/p1643-scope"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1643/source/reversed-early-return.nl"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1643/source/unsupported-one-return.nl")
set_tests_properties(p1643_scope.unit PROPERTIES TIMEOUT 180)
