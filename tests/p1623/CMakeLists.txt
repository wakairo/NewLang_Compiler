# tests/p1628 and tests/p1632 read this trace.
add_executable(p1623_probe tests/p1623/probe.c)
target_include_directories(p1623_probe PRIVATE src)
target_link_libraries(p1623_probe PRIVATE newlang_checked_c_node newlang_semantic)
