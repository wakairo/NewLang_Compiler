add_test(NAME p1203_negative.unit COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1203/negative.py" "$<TARGET_FILE:newlangc>")
