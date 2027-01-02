# Apply after the fixture-specific deferred timeout registrations so both
# the original ASan inventory and the Heavy overlay see the same limits.
function(_newlang_apply_ctest_timeout_budgets)
    if(NOT NEWLANG_SANITIZER STREQUAL "address")
        return()
    endif()

    set_tests_properties(
        p2234_guarded_division_rollback.unit
        PROPERTIES TIMEOUT 420)
endfunction()

cmake_language(DEFER CALL _newlang_apply_ctest_timeout_budgets)
