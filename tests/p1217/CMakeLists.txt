add_executable(p1217_observe tests/p1217/observe.c)
target_include_directories(p1217_observe PRIVATE src)
target_compile_options(p1217_observe PRIVATE -UNDEBUG)
target_link_libraries(p1217_observe PRIVATE newlang_checked_c_node)




