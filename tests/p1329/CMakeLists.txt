# Another original in the scope of the current one is an ordinary program.
add_test(NAME p1329_two_originals.unit COMMAND newlangc --check
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1329/N-two-originals.nl")
set_tests_properties(
    p1329_two_originals.unit PROPERTIES TIMEOUT 180)
