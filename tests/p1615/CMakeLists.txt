add_executable(p1615_probe tests/p1615/probe.c)
target_include_directories(p1615_probe PRIVATE src)
target_link_libraries(p1615_probe PRIVATE newlang_checked_c_node newlang_semantic)
target_link_options(p1615_probe PRIVATE -Wl,--wrap=malloc -Wl,--wrap=nl_h_custody_seal_result)

foreach(mode nested-identity later-sibling-seal-oom nested-entry-world-oom)
    add_test(NAME p1615_${mode}.unit COMMAND p1615_probe "${mode}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1615/source/ordered-unused.nl")
endforeach()
add_test(NAME p1615_nested-c17-staging-oom.unit COMMAND p1615_probe c17-staging-oom
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1615/source/ordered-unused.nl")
