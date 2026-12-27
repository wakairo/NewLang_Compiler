add_executable(p1579_probe tests/p1579/probe.c)
target_include_directories(p1579_probe PRIVATE src)
target_link_libraries(p1579_probe PRIVATE newlang_checked_c_node newlang_semantic)
target_link_options(p1579_probe PRIVATE -Wl,--wrap=malloc
    -Wl,--wrap=nl_h_custody_seal_result -Wl,--wrap=nl_usize_arithmetic_capture)
add_test(NAME p1579_identity.unit COMMAND p1579_probe identity
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1579/source/ledger-shared.nl")
add_test(NAME p1579_outer-nodes-oom.unit COMMAND p1579_probe outer-nodes-oom
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/p1579/source/parcels-extracted.nl")
