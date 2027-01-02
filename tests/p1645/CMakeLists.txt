
set(p1645_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1645/source")
foreach(mode native scope)
    add_test(NAME p1645_${mode}.unit COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1645/run.py" ${mode}
        "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_BINARY_DIR}/p1645-${mode}"
        "${p1645_source}")
    set_tests_properties(p1645_${mode}.unit PROPERTIES TIMEOUT 180)
endforeach()
