#ifndef NEWLANG_ORDINARY_NAME_H
#define NEWLANG_ORDINARY_NAME_H

#include <stddef.h>
#include <string.h>

/* Borrowed bytes; §21.8 ordinary-namespace admission. Member labels use
 * their resolved type's own namespace. */
typedef enum {
    NL_NAME_ADMISSIBLE,
    NL_NAME_CORE_UNIT,
    NL_NAME_CORE_BOOL,
    NL_NAME_CORE_NUMBER,
    NL_NAME_RESERVED_STRUCTURAL
} NLOrdinaryNameClass;

static inline NLOrdinaryNameClass nl_ordinary_name_class(const void *bytes,
                                                         size_t length)
{
    if (length == 4 && memcmp(bytes, "unit", 4) == 0)
        return NL_NAME_CORE_UNIT;
    if ((length == 4 && memcmp(bytes, "true", 4) == 0) ||
        (length == 5 && memcmp(bytes, "false", 5) == 0))
        return NL_NAME_CORE_BOOL;
    static const char numbers[][6] = {"i8",  "i16", "i32",   "i64", "u8",
                                      "u16", "u32", "u64",   "m8",  "m16",
                                      "m32", "m64", "usize", "byte"};
    for (size_t i = 0; i < sizeof(numbers) / sizeof(*numbers); ++i)
        if (strlen(numbers[i]) == length && !memcmp(bytes, numbers[i], length))
            return NL_NAME_CORE_NUMBER;
    if ((length == 2 && memcmp(bytes, "fn", 2) == 0) ||
        (length == 3 && memcmp(bytes, "let", 3) == 0) ||
        (length == 6 && memcmp(bytes, "return", 6) == 0) ||
        (length == 5 && memcmp(bytes, "match", 5) == 0) ||
        (length == 2 && memcmp(bytes, "if", 2) == 0) ||
        (length == 4 && memcmp(bytes, "else", 4) == 0) ||
        (length == 4 && memcmp(bytes, "loop", 4) == 0) ||
        (length == 8 && memcmp(bytes, "continue", 8) == 0) ||
        (length == 5 && memcmp(bytes, "break", 5) == 0))
        return NL_NAME_RESERVED_STRUCTURAL;
    return NL_NAME_ADMISSIBLE;
}

/* Static borrowed diagnostic strings for an inadmissible classification. */
static inline const char *nl_ordinary_name_code(NLOrdinaryNameClass kind)
{
    return kind == NL_NAME_RESERVED_STRUCTURAL ? "P12-RESERVED-STRUCTURAL-NAME"
                                               : "P10-RESERVED-NAME";
}
static inline const char *nl_ordinary_name_message(NLOrdinaryNameClass kind)
{
    if (kind == NL_NAME_CORE_UNIT)
        return "unit is a core spelling and cannot be an ordinary lexical name";
    if (kind == NL_NAME_CORE_BOOL)
        return "true and false are core bool literal spellings and cannot be "
               "ordinary lexical names";
    if (kind == NL_NAME_CORE_NUMBER)
        return "integer types and byte are core spellings and cannot be "
               "ordinary lexical names";
    return "structural spelling is reserved from the ordinary lexical "
           "namespace";
}

#endif
