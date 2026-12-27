set(p1682_sources "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1682/source")
add_test(NAME p1682_cli_native.integration COMMAND "${Python3_EXECUTABLE}" -B
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1682/run.py"
    "$<TARGET_FILE:newlangc>" "${CMAKE_C_COMPILER}" "${p1682_sources}")
foreach(case tail-let tail-discard)
    add_test(NAME p1682_${case}_rollback.unit COMMAND p1673_probe helper-oom
        "${p1682_sources}/${case}.nl" unused)
    set_tests_properties(p1682_${case}_rollback.unit PROPERTIES TIMEOUT 90)
endforeach()
