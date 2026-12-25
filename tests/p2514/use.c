/* Calls a generated library through its header only. With an argument, it makes
 * the numbered call, each of which breaks one check of section 31.1. */
#include "library.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EXPECT(condition)                                                      \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "line %d: %s\n", __LINE__, #condition);            \
            exit(2);                                                           \
        }                                                                      \
    } while (0)

/* An address that no call may read or write. */
static void *at(uintptr_t address)
{
    return (void *)address;
}

static void right_calls(void)
{
    EXPECT(cfg_value_kind(NULL) == 0);
    EXPECT(cfg_value_kind("") == 1);
    EXPECT(cfg_value_kind("on") == 2);
    EXPECT(text_length("") == 0 && text_length("three\0four") == 5);

    uint8_t text[4] = {5, 6, 7, 6};
    size_t out = 9;
    EXPECT(cfg_find(text, 4, 6, &out) && out == 1);
    EXPECT(!cfg_find(text, 1, 6, &out) && out == 0);
    EXPECT(!cfg_find(at(1), 0, 6, &out));
    EXPECT(!cfg_find(at(UINTPTR_MAX), 0, 6, &out));

    bool flags[4] = {false, false, false, true};
    const int32_t number = -8;
    EXPECT(first_or(NULL, flags, 3) == 3);
    EXPECT(first_or(&number, flags, 3) == -8);
    flags[3] = false;
    EXPECT(first_or(&number, flags, 3) == 3);

    uint32_t words[3] = {1, 2, 3};
    EXPECT(copy_first(NULL, 0, words, 3) == 1);
    EXPECT(copy_first(NULL, SIZE_MAX, words, 3) == 1);
    EXPECT(copy_first(words, 3, NULL, SIZE_MAX) == 2);
    EXPECT(copy_first(words, 0, words, 3) == 3);
    EXPECT(copy_first(words, 3, words, 0) == 4);
    EXPECT(copy_first(at(1), 0, words, 3) == 3);
    EXPECT(copy_first(words + 1, 1, words, 1) == 0 && words[0] == 2);
    words[0] = 9;
    EXPECT(copy_first(words, 2, words + 1, 2) == 0 && words[1] == 9);

    uint16_t pair[2] = {1, 2};
    uint64_t seen = 7;
    set_pair(pair, &seen, 4);
    EXPECT(pair[0] == 1 && pair[1] == 4);
    seen = 8;
    set_pair(pair, &seen, 5);
    EXPECT(pair[1] == 4);

    uint8_t bytes[8] = {0};
    int8_t *const middle = (int8_t *)bytes + 3;
    EXPECT(mixed(bytes, 3, middle, 2, bytes + 5, 3) == 2);
    EXPECT(mixed(bytes, 8, middle, 0, bytes, 8) == 0);
    EXPECT(mixed(bytes, 3, middle, 1, bytes, 3) == 1);

    EXPECT(is_seven(7, 7, 7, 7, 7, 7, 7, 7, true));
    EXPECT(!is_seven(7, 7, 7, 7, 7, 7, 8, 7, true));
    EXPECT(!is_seven(7, 7, 7, 7, 7, 7, 7, 7, false));
    EXPECT(same_byte(200) == 200 && same_word(UINT32_MAX) == UINT32_MAX);
    bool first = true;
    uint8_t from = 200, to = 1;
    EXPECT(choose(&first, &from, &to) == 200 && to == 1);
    first = false;
    EXPECT(choose(&first, &from, &to) == 200 && to == 200);
    EXPECT(next_column(&out, 40) == 48 && out == 40);
    nothing();
    EXPECT(export(3, 3) && !export(3, 4));
}

static void wrong_call(int number)
{
    union {
        uint8_t bytes[64];
        uint16_t halves[32];
        uint32_t words[16];
        uint64_t wide[8];
        size_t sizes[8];
        bool flags[64];
    } m = {{0}};
    const uint32_t *const words = m.words;
    size_t out = 0;
    switch (number) {
#define CALL(line, call)                                                       \
    case line:                                                                 \
        (void)(call);                                                          \
        break
        /* 1: function, argument */
        CALL(1, cfg_find(NULL, 3, 1, &out));
        CALL(2, cfg_find(NULL, 0, 1, &out));
        CALL(3, cfg_find(m.bytes, 3, 1, NULL));
        CALL(4, text_length(NULL));
        CALL(5, first_or(NULL, NULL, 1));
        CALL(6, set_pair(NULL, m.wide, 1));
        CALL(7, set_pair(m.halves, NULL, 1));
        /* 2 */
        CALL(8, cfg_find(m.bytes, (size_t)PTRDIFF_MAX + 1, 1, &out));
        CALL(9, copy_first(words, PTRDIFF_MAX / 4 + 1, NULL, 0));
        CALL(10, copy_first(words, SIZE_MAX / 4 + 2, NULL, 0));
        CALL(11, copy_first(NULL, 0, m.words, SIZE_MAX));
        /* 3 */
        CALL(12, cfg_find(at(UINTPTR_MAX - 3), 4, 1, &out));
        CALL(13, copy_first(NULL, 0, at(UINTPTR_MAX - 3), 1));
        CALL(14, first_or(at(UINTPTR_MAX - 3), m.flags, 1));
        /* 4 */
        CALL(15, cfg_find(m.bytes, 9, 1, &m.sizes[1]));
        CALL(16, cfg_find(m.bytes + 15, 1, 1, &m.sizes[1]));
        CALL(17, cfg_find(m.bytes, 64, 1, &m.sizes[3]));
        CALL(18, cfg_find(m.bytes + 10, 2, 1, &m.sizes[1]));
        CALL(19, set_pair(m.halves + 3, m.wide, 1));
        CALL(20, mixed(m.bytes, 4, (int8_t *)m.bytes + 3, 2, m.bytes + 8, 4));
        CALL(21, mixed(m.bytes, 4, (int8_t *)m.bytes + 7, 2, m.bytes + 8, 4));
        /* 5 */
        CALL(22, copy_first(at((uintptr_t)words + 1), 1, NULL, 0));
        CALL(23, copy_first(NULL, 0, at((uintptr_t)words + 2), 1));
        CALL(24, first_or(at((uintptr_t)words + 3), m.flags, 1));
        CALL(25, cfg_find(m.bytes, 1, 1, at((uintptr_t)(m.sizes + 2) + 4)));
        CALL(26, set_pair(at((uintptr_t)m.halves + 1), m.wide + 4, 1));
    default:
        exit(3);
    }
}

int main(int argc, char **argv)
{
    if (argc == 2)
        wrong_call(atoi(argv[1]));
    else
        right_calls();
    return 0;
}
