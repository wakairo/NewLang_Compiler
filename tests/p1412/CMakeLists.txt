# Finite CHECK-issued seal allocations, with the original OOM,
# rollback/no-clobber/retry assertions. No open-ended malloc sweep.
add_test(NAME p1412_cli_native.integration COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1412/native_ci.py" "$<TARGET_FILE:newlangc>"
    "${CMAKE_C_COMPILER}" "${NEWLANG_SANITIZER}")
set_tests_properties(p1412_cli_native.integration PROPERTIES TIMEOUT 120)
