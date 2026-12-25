# Hashes the name and the content of each compiler source. The result does not
# depend on the build directory, the time or the state of a repository.
file(GLOB sources RELATIVE "${ROOT}"
    "${ROOT}/src/*.c" "${ROOT}/src/*.h" "${ROOT}/include/newlang/*.h")
list(SORT sources)
set(listing "")
foreach(source IN LISTS sources)
    file(SHA256 "${ROOT}/${source}" hash)
    string(APPEND listing "${hash} ${source}\n")
endforeach()
string(SHA256 identity "${listing}")
file(WRITE "${OUTPUT}"
    "#define NEWLANG_SOURCE_IDENTITY \"sha256:${identity}\"\n")
