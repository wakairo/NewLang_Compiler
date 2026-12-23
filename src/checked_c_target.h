#ifndef NEWLANG_CHECKED_C_TARGET_H
#define NEWLANG_CHECKED_C_TARGET_H

/* GCC PR ipa/114207: GCC before 12.5, 13.4 and 14.2 can lose a store through a
 * pointer parameter in valid C17, at -O2, -O3 or -Os, without a diagnostic.
 * Refuse every GCC below the oldest release that CI tests. */
#define NL_C17_GCC_VERSION_GUARD                                               \
    "#if defined(__GNUC__) && !defined(__clang__) && "                         \
    "(__GNUC__ < 14 || (__GNUC__ == 14 && __GNUC_MINOR__ < 2))\n"              \
    "#error \"NewLang C17 requires GCC 14.2 or later, or Clang; "              \
    "older GCC can miscompile valid C (PR114207)\"\n"                          \
    "#endif\n"

/* Generated C17 precondition, after <stdint.h>. sizeof alone counts C bytes,
 * not bits: an SDK's uint8_t spelling does not establish NewLang u8 width.
 * This rejects unsupported targets; it does not define a portable ABI. */
#define NL_C17_U8_TARGET_GUARD                                                 \
    NL_C17_GCC_VERSION_GUARD                                                   \
    "#include <limits.h>\n"                                                    \
    "_Static_assert(CHAR_BIT == 8, \"NewLang C17 requires 8-bit bytes\");\n"   \
    "_Static_assert(UINT8_MAX == 255 && sizeof(uint8_t) == 1 && "              \
    "((uint8_t)-1) == 255, "                                                   \
    "\"NewLang C17 requires exact 8-bit uint8_t\");\n"

#endif
