add_test(NAME p1208_negative.unit COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1208/negative.py" "$<TARGET_FILE:newlangc>")
add_test(NAME p1208_c268_placement.unit COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1208/c268/gate.py" candidate
    "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${CMAKE_C_COMPILER}"
    "${CMAKE_CURRENT_BINARY_DIR}/p1208-c268-placement")
