# Apply after the fixture-specific deferred timeout registrations so both
# the original ASan inventory and the Heavy overlay see the same limits.
function(_newlang_apply_ctest_timeout_budgets)
    if(NOT NEWLANG_SANITIZER STREQUAL "address")
        set_tests_properties(p1738_guarded_scoped_helper_native.integration
            PROPERTIES TIMEOUT 240)
        return()
    endif()

    set_tests_properties(
        p1738_guarded_scoped_helper_rollback.unit
        p1745_direct_policy_writer_rollback.unit
        p1749_named_writer_unit_rollback.unit
        p1760_sibling_first_rollback.unit
        p1764_caller_selected_writer_rollback.unit
        p1769_direct_displaced_writer_rollback.unit
        PROPERTIES TIMEOUT 180)
    set_tests_properties(
        p2011_composed_post_loan_readonly_result_use.integration
        p2014_selected_readonly_consumer.integration
        p990_new_native.integration
        PROPERTIES TIMEOUT 240)
    set_tests_properties(
        p1738_guarded_scoped_helper_native.integration
        p1748_named_policy_writer_rollback.unit
        p1782_observed_mode_rollback.unit
        p1786_displaced_mode_rollback.unit
        p1790_mixed_field_rollback.unit
        p1802_mixed_snapshot_rollback.unit
        p1810_distinct_registered_writers_rollback.unit
        p1817_midpoint_rollback.unit
        p1829_saved_route_rollback.unit
        PROPERTIES TIMEOUT 300)
    set_tests_properties(
        p1291_named_oom.integration
        p1299_named_oom.integration
        p1778_independent_writer_rollback.unit
        p1822_saved_midpoint_rollback.unit
        PROPERTIES TIMEOUT 360)
    set_tests_properties(
        p2234_guarded_division_rollback.unit
        PROPERTIES TIMEOUT 420)
endfunction()

cmake_language(DEFER CALL _newlang_apply_ctest_timeout_budgets)
