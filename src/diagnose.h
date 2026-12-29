#ifndef NEWLANG_DIAGNOSE_H
#define NEWLANG_DIAGNOSE_H

#include "function_body_internal.h"
#include "newlang/semantic.h"

/* More than one finding from one check (#2584).
 *
 * The verdict, the exit status and the first diagnostic belong to the check of
 * the source as it was written. This part only runs after that check refused
 * it. It changes a copy so that the refused place passes, checks the copy, and
 * reports what is refused next. No assumption can reach the verdict, because
 * nothing in the checker knows of one. */

typedef enum {
    NL_FIX_SAFE,   /* the meaning is certain; a tool may apply it */
    NL_FIX_LIKELY, /* probably what was meant */
    NL_FIX_PERSON  /* only the author can choose */
} NLFixTrust;

typedef enum {
    NL_FIX_SPELLING, /* the same program, in a form of the specification */
    NL_FIX_BRANCH,   /* test the condition, and say what happens otherwise */
    NL_FIX_PROMISE,  /* make the caller responsible */
    NL_FIX_TYPE,     /* another type, for example a wider one */
    NL_FIX_ASSERT    /* stop the program where the condition is false */
} NLFixKind;

/* Replaces the bytes at the span. An empty span inserts. */
typedef struct {
    NLSourceSpan at;
    char *text; /* owned */
} NLEdit;

enum {
    NL_REPAIR_EDITS = 64,
    NL_REPAIR_FIXES = 4
};

/* Something to tell the author. Without edits it is only words. The spans are
 * those of the copy that was refused. */
typedef struct {
    NLFixKind kind;
    NLFixTrust trust;
    NLEdit edits[NL_REPAIR_EDITS];
    size_t edit_count;
    char *words;           /* owned; may be NULL */
    bool apply_if_checked; /* a supported likely spelling for --fix */
} NLFix;

typedef struct {
    /* What makes the copy pass this place. Never shown. */
    NLEdit edits[NL_REPAIR_EDITS];
    size_t edit_count;
    /* The edits may have changed what the program means. A missing proof that
     * is found later in the same function is then not reported. */
    bool guess;
    bool leaves; /* the rest of the function is not checked any more */
    NLFix fixes[NL_REPAIR_FIXES];
    size_t fix_count;
    bool failed; /* out of host memory */
} NLRepair;

/* One refusal of one text. */
typedef struct {
    const char *text; /* the copy, with a zero after it */
    size_t length;
    NLCheckDiagnostic diagnostic;
    NLDiagnosticPath path;
    bool parsed;          /* the text is a unit; the checker refused it */
    const char *source;   /* what the author wrote */
    const size_t *origin; /* where each byte of the text is in it */
} NLRefusal;

/* Fills an empty repair and returns true, or returns false when there is no
 * candidate with this number. A candidate can have only something to show.
 * Candidates are asked for in order, from 0. A candidate is dropped when the
 * copy is still refused at the same place, or inside a text that it inserted.
 */
typedef bool NLRepairer(const NLRefusal *refusal, unsigned attempt,
                        NLRepair *out);
NLRepairer nl_diagnose_syntax; /* spelling, names and types */
NLRepairer nl_diagnose_proof;  /* conditions without a proof */

/* Show bounds from the failed proof, plus the comparison for a typed constant.
 */
void nl_diagnose_arithmetic_hint(FILE *stream, const NLSource *source,
                                 const NLRefusal *refusal);

/* Both take a printf format and set `failed` when the host has no memory. */
void nl_repair_edit(NLRepair *repair, NLSourceSpan at, const char *format, ...)
    __attribute__((format(printf, 3, 4)));
NLFix *nl_repair_fix(NLRepair *repair, NLFixKind kind, NLFixTrust trust,
                     const char *format, ...)
    __attribute__((format(printf, 4, 5)));
/* Adds an edit to the last fix. */
void nl_fix_edit(NLRepair *repair, NLSourceSpan at, const char *format, ...)
    __attribute__((format(printf, 3, 4)));
void nl_repair_clear(NLRepair *repair);

/* What the author wrote at this place of the copy, without the texts that were
 * inserted, and with those that were replaced. */
NLSourceSpan nl_original_place(const NLRefusal *refusal, NLSourceSpan at);
/* This byte of the copy is one of the source. */
bool nl_original_byte(const NLRefusal *refusal, size_t at);

/* The word is in the text, and not only a part of a longer one. */
bool nl_has_word(const char *text, size_t length, const char *word,
                 size_t word_length);

typedef enum {
    NL_RECHECK_ACCEPTED,
    NL_RECHECK_REFUSED, /* *out is filled except for the text */
    NL_RECHECK_FAILED   /* the host, or a refusal without a place */
} NLRecheck;
typedef NLRecheck NLRechecker(void *context, const NLSource *copy,
                              NLRefusal *out);

/* Writes the checked unit and lists the spelling edits that were applied. */
NLRecheck nl_fix_source(FILE *stream, FILE *notes, const NLSource *source,
                        NLRechecker *recheck, void *context);

/* Reports advice for the original refusal without checking edited copies. */
void nl_diagnose_first(FILE *stream, const NLSource *source,
                       const NLRefusal *first);

/* Reports what else is refused after `first`, which has been reported. At most
 * `each` findings of one function are shown; zero shows all of them. */
void nl_diagnose_more(FILE *stream, const NLSource *source,
                      const NLRefusal *first, size_t each, NLRechecker *recheck,
                      void *context);

#endif
