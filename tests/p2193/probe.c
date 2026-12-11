#include "newlang/checked_c_node.h"
#include <stdio.h>
#include <stdlib.h>

#include "../support/node_checked.h"

static bool emit(const char *path)
{
    TestNode n = {0};
    CHECK(node_checked_load(path, &n));
    char *code = NULL;
    size_t length = 0;
    const bool ok =
        nl_checked_c_node(n.entry, &code, &length) == NL_NODE_C_OK && code &&
        length && fwrite(code, 1, length, stdout) == length;
    free(code);
    node_checked_destroy(&n);
    return ok;
}

int main(int argc, char **argv)
{
    return argc == 2 && emit(argv[1]) ? 0 : 1;
}
