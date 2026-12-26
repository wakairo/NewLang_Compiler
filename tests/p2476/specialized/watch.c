#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Report each request, each number and link that a local receives, and what a
 * node holds when it is released. The request that P2476_FAIL names is
 * refused. A node is a link and a u8. */
void *__real_malloc(size_t size);
void __real_free(void *address);
void *__wrap_malloc(size_t size);
void __wrap_free(void *address);
void watch_number(unsigned long long value);
void watch_link(bool some, uintptr_t target);

typedef struct {
    struct {
        uint8_t tag;
        uintptr_t some;
    } link;
    uint8_t payload;
} Node;
enum {
    LIVE = 16,
    SOME = 2
};
static void *live[LIVE];
static size_t names[LIVE], requests;

void *__wrap_malloc(size_t size)
{
    const char *const chosen = getenv("P2476_FAIL");
    const size_t name = ++requests;
    void *const address = chosen && strtoul(chosen, NULL, 10) == name
                              ? NULL
                              : __real_malloc(size);
    printf("%c%zu:%zu ", address ? 'A' : 'N', name, size);
    for (size_t i = 0; address && i < LIVE; ++i)
        if (!live[i]) {
            live[i] = address;
            names[i] = name;
            break;
        }
    return address;
}

void watch_number(unsigned long long value)
{
    printf("%llu ", value);
}

void watch_link(bool some, uintptr_t target)
{
    if (!some) {
        fputs("- ", stdout);
        return;
    }
    for (size_t i = 0; i < LIVE; ++i)
        if (live[i] && (uintptr_t)live[i] == target) {
            printf("@%zu ", names[i]);
            return;
        }
    fputs("@local ", stdout);
}

void __wrap_free(void *address)
{
    for (size_t i = 0; i < LIVE; ++i)
        if (address && live[i] == address) {
            Node node;
            memcpy(&node, address, sizeof(node));
            printf("F%zu( ", names[i]);
            watch_link(node.link.tag == SOME, node.link.some);
            watch_number(node.payload);
            fputs(") ", stdout);
            live[i] = NULL;
            __real_free(address);
            return;
        }
    fputs("a free of memory that is not live\n", stderr);
    abort();
}
