if(BUILD_TESTING)
    find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)
    add_test(NAME p1492_guarded_usize_native.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1492/native.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1492"
        "${CMAKE_CURRENT_BINARY_DIR}/p1492-native" "${NEWLANG_SANITIZER}")
    set_tests_properties(p1492_guarded_usize_native.integration PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
endif()
