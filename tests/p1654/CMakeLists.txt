
set(p1654_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1654/selection.nl")
set(p1654_discard "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1654/discard.nl")
set(p1658_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1658/local-let.nl")
set(p1662_source "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1662/local-let.nl")
set(p1668_divide "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1668/divide.nl")
set(p1668_remainder "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1668/remainder.nl")
add_test(NAME p1654_native_scope.unit COMMAND "${Python3_EXECUTABLE}" -B
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1654/run.py"
    "$<TARGET_FILE:newlangc>" "${CMAKE_CURRENT_BINARY_DIR}/p1654-native"
    "${p1654_source}" "${p1654_discard}" "${p1658_source}" "${p1662_source}"
    "${p1668_divide}" "${p1668_remainder}")

