if(BUILD_TESTING)
    add_test(NAME p2443_supported_gcc.integration
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/check.py"
        "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
    set_tests_properties(p2443_supported_gcc.integration PROPERTIES TIMEOUT 120)
endif()
