/* Record what a generated program does to its allocated nodes. The program is
 * compiled with -fsanitize=thread and linked without that runtime, so that it
 * calls the functions below at every memory access. No name, layout of a
 * statement or hook of the generated C is used. The program is not changed:
 * only malloc can be told to fail (TRACE_FAIL=n).
 *
 *   +1  x2      request 1 succeeded, request 2 failed
 *   1=->2,-|7   node 1 changed: first link to node 2, second None, payload 7
 *   r1.0        first link of node 1 was read (r1.v: the payload)
 *   -1          node 1 was released; -? is not the start of a live node
 *
 * A mark ! says that the node had already been released. Released memory is
 * kept, so that a later access is recorded instead of undefined. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef LINKS
#error "LINKS: number of link fields before the u8 payload"
#endif
#ifndef SOME
#error "SOME: tag of Some; None is SOME - 1"
#endif
enum {
    NODE = LINKS * 16 + 8,
    SLACK = 64,
    FILL = 0xEE
};
void *__real_malloc(size_t);
void *__wrap_malloc(size_t);
void __wrap_free(void *);
uintptr_t trace_block(size_t);
static struct {
    unsigned char *p;
    char shown[LINKS * 8 + 24];
    int live;
} blocks[16];
static size_t count;
static char last_read[32];
static size_t last_at;
static int find(uintptr_t p)
{
    for (size_t i = 0; i < count; ++i)
        if (blocks[i].p && p - (uintptr_t)blocks[i].p < NODE + SLACK)
            return (int)i;
    return -1;
}
static void link_text(char *text, const unsigned char *p)
{
    uintptr_t to;
    memcpy(&to, p + 8, sizeof to);
    const int i = find(to);
    if (p[0] == SOME - 1)
        strcpy(text, "-");
    else if (p[0] != SOME)
        sprintf(text, "tag%d", p[0]);
    else if (i < 0 || (uintptr_t)blocks[i].p != to)
        strcpy(text, "->?");
    else
        sprintf(text, "->%d", i + 1);
}
/* Report nodes whose fields changed since the last event. A node whose fields
 * are not all written yet is reported when they are. */
static void changes(void)
{
    for (size_t i = 0; i < count; ++i) {
        const unsigned char *p = blocks[i].p;
        if (!p)
            continue;
        int whole = p[LINKS * 16] != FILL;
        for (size_t k = 0; k < LINKS; ++k)
            whole &= p[k * 16] != FILL;
        if (!whole)
            continue;
        char text[sizeof blocks[i].shown], *end = text;
        for (size_t k = 0; k < LINKS; ++k) {
            if (k)
                *end++ = ',';
            link_text(end, p + k * 16);
            end += strlen(end);
        }
        sprintf(end, "|%d", p[LINKS * 16]);
        for (size_t k = NODE; k < NODE + SLACK; ++k)
            if (p[k] != FILL) {
                strcat(text, " out");
                break;
            }
        if (!strcmp(text, blocks[i].shown))
            continue;
        last_read[0] = 0;
        printf("%zu%s=%s\n", i + 1, blocks[i].live ? "" : "!", text);
        strcpy(blocks[i].shown, text);
    }
}
static uintptr_t last_write;
/* Called before the write, so this reports the earlier ones. The tag and the
 * payload of one link may be written one after the other. */
static void write_at(uintptr_t p)
{
    const int i = find(p);
    if (i < 0 || p != last_write + 8 ||
        (p - (uintptr_t)blocks[i].p) % 16 != 8 ||
        p - (uintptr_t)blocks[i].p >= LINKS * 16)
        changes();
    last_write = p;
}
static void read_at(uintptr_t p)
{
    changes();
    last_write = 0;
    const int i = find(p);
    if (i < 0)
        return;
    const size_t at = p - (uintptr_t)blocks[i].p;
    char text[32], field[8] = "v";
    if (at < LINKS * 16)
        snprintf(field, sizeof field, "%d", (int)(at / 16));
    snprintf(text, sizeof text, "r%d.%s%s", i + 1, field,
             blocks[i].live ? "" : "!");
    /* One read of a field may take several accesses, in ascending order. */
    if (strcmp(text, last_read) || at <= last_at)
        puts(text);
    strcpy(last_read, text);
    last_at = at;
}
static void finish(void)
{
    changes();
    puts("end");
}
void *__wrap_malloc(size_t size)
{
    changes();
    last_read[0] = 0;
    if (!count) {
        atexit(finish);
        setvbuf(stdout, NULL, _IOLBF, 0);
    }
    const char *fail = getenv("TRACE_FAIL");
    if (count == sizeof blocks / sizeof blocks[0])
        abort();
    const size_t i = count++;
    if (size != NODE)
        printf("size%zu ", size);
    if (fail && (size_t)atoi(fail) == i + 1) {
        printf("x%zu\n", i + 1);
        return NULL;
    }
    printf("+%zu\n", i + 1);
    blocks[i].p = __real_malloc(size + NODE + SLACK);
    if (!blocks[i].p)
        abort();
    memset(blocks[i].p, FILL, NODE + SLACK);
    blocks[i].live = 1;
    return blocks[i].p;
}
void __wrap_free(void *p)
{
    changes();
    last_read[0] = 0;
    const int i = p ? find((uintptr_t)p) : -1;
    if (!p)
        puts("-0");
    else if (i < 0 || blocks[i].p != p)
        puts("-?");
    else {
        printf("-%d%s\n", i + 1, blocks[i].live ? "" : "!");
        blocks[i].live = 0;
    }
}
/* For the broken programs: the address of node i, or of unrelated memory. */
uintptr_t trace_block(size_t i)
{
    static _Alignas(16) unsigned char other[NODE + SLACK];
    return i ? (uintptr_t)blocks[i - 1].p : (uintptr_t)other;
}

void __tsan_init(void);
void __tsan_func_entry(void *);
void __tsan_func_exit(void);
void *__tsan_memcpy(void *, const void *, size_t);
void *__tsan_memset(void *, int, size_t);
void __tsan_read_range(void *, size_t);
void __tsan_write_range(void *, size_t);
void __tsan_init(void)
{
}
void __tsan_func_entry(void *p)
{
    (void)p;
}
void __tsan_func_exit(void)
{
    changes();
}
#define ACCESS(name)                                                           \
    void __tsan_read##name(void *);                                            \
    void __tsan_write##name(void *);                                           \
    void __tsan_read##name(void *p)                                            \
    {                                                                          \
        read_at((uintptr_t)p);                                                 \
    }                                                                          \
    void __tsan_write##name(void *p)                                           \
    {                                                                          \
        write_at((uintptr_t)p);                                                \
    }
ACCESS(1)
ACCESS(2)
ACCESS(4)
ACCESS(8)
ACCESS(16)
ACCESS(_volatile1)
ACCESS(_volatile2)
ACCESS(_volatile4)
ACCESS(_volatile8)
ACCESS(_volatile16)
ACCESS(_unaligned2)
ACCESS(_unaligned4)
ACCESS(_unaligned8)
ACCESS(_unaligned16)
void __tsan_read_range(void *p, size_t n)
{
    for (size_t k = 0; k < n; k += 8)
        read_at((uintptr_t)p + k);
}
void __tsan_write_range(void *p, size_t n)
{
    (void)n;
    write_at((uintptr_t)p);
}
void *__tsan_memcpy(void *to, const void *from, size_t n)
{
    __tsan_read_range((void *)(uintptr_t)from, n);
    memcpy(to, from, n);
    changes();
    return to;
}
void *__tsan_memset(void *p, int c, size_t n)
{
    changes();
    memset(p, c, n);
    return p;
}
