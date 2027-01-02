#ifndef NEWLANG_SOURCE_WORD_INTERNAL_H
#define NEWLANG_SOURCE_WORD_INTERNAL_H

#include "newlang/source.h"
#include <string.h>

static inline bool nl_source_word(const NLSource *source, NLSourceSpan span,
                                  const char *word)
{
    NLSourceView text;
    return nl_source_view(source, span, &text) && text.length == strlen(word) &&
           !memcmp(text.bytes, word, text.length);
}

#endif
