set(p1687_sources "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1687/source")
add_test(NAME p1687_cli_native.integration COMMAND "${Python3_EXECUTABLE}" -B
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1687/run.py"
    "$<TARGET_FILE:newlangc>" "${p1687_sources}")
add_test(NAME p1687_local_product_rollback.unit COMMAND p1673_probe
    local-product-oom "${p1687_sources}/copy-tail.nl" unused)
set_tests_properties(p1687_local_product_rollback.unit PROPERTIES TIMEOUT 90)
