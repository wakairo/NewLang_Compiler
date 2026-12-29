#include "foreign.h"
#include "lib.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

uint32_t next_id(void)
{
    static uint32_t calls;
    ++calls;
    printf("C%" PRIu32 " ", calls);
    return calls;
}

int main(int argc, char **argv)
{
    size_t result = 0;
    if (argc != 2)
        return 2;
    if (strcmp(argv[1], "direct") == 0)
        result = direct_case();
    else if (strcmp(argv[1], "forward") == 0)
        result = forward_case();
    else
        return 2;
    printf("V%zu\n", result);
    return 0;
}
