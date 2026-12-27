#ifndef NEWLANG_REPORT_H
#define NEWLANG_REPORT_H

#include "diagnose.h"
#include "semantic_internal.h"

/* What the compiler tells, for a person or for a tool (#2584).
 *
 * Both forms come from the same data. The JSON form has one object on each
 * line, so that what was written stays readable when the search is stopped.
 * A null says that the compiler does not have the information; nothing is
 * guessed. docs/diagnostic-json.md describes the records. */
typedef struct NLReport {
    FILE *stream;
    bool json;
} NLReport;

/* How a refusal was found. The check of the source itself gives number 1. */
typedef struct {
    size_t number;
    /* Refusals whose places were changed in the copy to get here, in the same
     * function and in others. */
    const size_t *assumed, *elsewhere;
    size_t assumed_count, elsewhere_count;
    bool words; /* the text form says that a condition was assumed */
} NLFound;

bool nl_report_start(const NLReport *report, const char *version);
bool nl_report_error(const NLReport *report, const NLDiagnostic *diagnostic);
bool nl_report_refusal(const NLReport *report, const NLSource *source,
                       const NLCheckDiagnostic *diagnostic,
                       const NLDiagnosticPath *path, const NLFound *found);
/* The edits and the operation of the repair have places of the source. */
bool nl_report_advice(const NLReport *report, const NLSource *source,
                      size_t number, const NLRepair *repair);
/* Whether a copy that has the condition of the advice passes the place. When
 * it does not, `instead` is an assertion that does, or NULL. */
bool nl_report_checked(const NLReport *report, const NLSource *source,
                       size_t number, bool enough, const NLFix *instead);
/* The rest of the function is not checked. */
bool nl_report_left(const NLReport *report, const NLSource *source,
                    size_t number, NLSourceSpan function);
bool nl_report_unentered(const NLReport *report, const NLSource *source,
                         const NLUnenteredArms *known);
bool nl_report_end(const NLReport *report, int status, const char *search);

#endif
