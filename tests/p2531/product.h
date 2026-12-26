/* The header of a product, with names that generated C also uses. */
#ifndef PRODUCT_H
#define PRODUCT_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#define len 12345
#define text(x) #x
#define plus(a, b) ((a) + (b))
typedef struct List {
    char data[64];
    size_t used;
} List;
struct tagged;
int list_put(List *l, const char *s, size_t n);
size_t list_used(const List *l);
void list_join(List *to, const struct tagged *from);
void sort4(int *v);
unsigned sum(const unsigned char *p, size_t n);
void move(unsigned char *to, size_t to_n, const unsigned char *from, size_t n);
void maybe(const uint32_t *p, size_t n, _Bool *out);
void bump(int *x, const int *by);
int is_big(uint64_t v);
long long tick(void);
#endif
