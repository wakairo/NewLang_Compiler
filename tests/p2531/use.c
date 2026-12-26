#include "product.h"
#undef len
#include "library.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

struct tagged {
    size_t used;
};
int list_put(List *l, const char *s, size_t n)
{
    assert(s);
    if (n > sizeof l->data - l->used)
        return -1;
    memcpy(l->data + l->used, s, n);
    l->used += n;
    return 0;
}
size_t list_used(const List *l)
{
    return l->used;
}
void list_join(List *to, const struct tagged *from)
{
    to->used += from->used;
}
void sort4(int *v)
{
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 3; ++j)
            if (v[j] > v[j + 1]) {
                int t = v[j];
                v[j] = v[j + 1];
                v[j + 1] = t;
            }
}
unsigned sum(const unsigned char *p, size_t n)
{
    unsigned s = 0;
    assert(p);
    while (n--)
        s += *p++;
    return s;
}
void move(unsigned char *to, size_t to_n, const unsigned char *from, size_t n)
{
    assert(to && from);
    memcpy(to, from, n < to_n ? n : to_n);
}
void maybe(const uint32_t *p, size_t n, _Bool *out)
{
    *out = !p && !n;
    assert(!p || (uintptr_t)p % 4 == 0);
}
void bump(int *x, const int *by)
{
    *x += *by;
}
int is_big(uint64_t v)
{
    return v > UINT32_MAX ? 7 : 0;
}
static long long now;
long long tick(void)
{
    return ++now;
}

/* Without an argument, the right calls. With one, a call that stops, or for a
 * number from 10, the nearest one that does not. */
int main(int argc, char **argv)
{
    static uint8_t b[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    List l = {{0}, 0};
    struct tagged t = {4};
    int32_t x = 1, y = 2;
    switch (argc > 1 ? atoi(argv[1]) : 0) {
    case 1:
        copy(b, 4, b + 3, 4);
        return 0;
    case 2:
        copy(b, 4, b, 4);
        return 0;
    case 3:
        used(NULL);
        return 0;
    case 4:
        join(&l, (const struct tagged *)(const void *)&l);
        return 0;
    case 5:
        add_name(&l, (const uint8_t *)l.data, 1);
        return 0;
    case 6:
        add(&x, &x);
        return 0;
    case 11:
        copy(b, 4, b + 4, 4);
        return 0;
    case 12:
        copy(b, 4, b + 2, 0);
        return 0;
    case 14:
        join(&l, &t);
        return 0;
    case 15:
        add_name(&l, b, 1);
        return 0;
    case 16:
        add(&x, &y);
        return 0;
    /* Section 31.2 cannot find this: the promise of the caller forbids it. */
    case 25:
        add_name(&l, (const uint8_t *)l.data + 1, 1);
        return 0;
    }
    assert(add_name(&l, (const uint8_t *)"abc", 3) == 0 && used(&l) == 3);
    assert(!memcmp(l.data, "abc", 3));
    assert(add_name(&l, (const uint8_t *)"abc", 0) == -2 && both(&l, &l) == 6);
    join(&l, &t);
    assert(used(&l) == 7);
    assert(smallest(4, 3, 9, -2) == -2);
    assert(total(b, 3) == 6 && total(b, 0) == 0 && empty_heap() == 0);
    uint32_t w[2] = {0, 0};
    assert(none(NULL, 5) && !none(w, 2) && !none(w, 0));
    assert(twice(21) == 42 && big(1ull << 40) && !big(3));
    add(&x, &y);
    assert(x == 3 && ticks() == 3 && tick() == 5);
    int p[2];
    assert(pipe(p) == 0 && write(p[1], "A", 1) == 1);
    assert(first_byte(p[0]) == 'A' && first_byte(-1) == -1);
    assert(write(p[1], "\1\2\3\4", 4) == 4);
    assert(receive_twice(p[0], -1) == 3 && receive_twice(-1, p[0]) == 7);
    assert(receive_twice(-1, -1) == 1001);
    assert(refill(0) == 18 && refill(6) == 7 && refill(-1) == -2);
    close(p[0]);
    close(p[1]);
    assert(sum_of(2, 3) == 5);
    return 0;
}
