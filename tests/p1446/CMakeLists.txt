add_executable(p1446_probe tests/p1446/probe.c)
target_link_libraries(p1446_probe PRIVATE newlang_semantic newlang_parser)
add_test(NAME p1446_internal_argument.unit COMMAND p1446_probe)
