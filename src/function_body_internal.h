#ifndef NEWLANG_FUNCTION_BODY_INTERNAL_H
#define NEWLANG_FUNCTION_BODY_INTERNAL_H

#include "semantic_internal.h"

/* Retain the actual body in the same unpublished signature transaction. */
NLCheckStatus nl_sem_register_source_function(NLSemanticContext *, const char *,
                                              const NLTypeId *, size_t,
                                              NLTypeId, NLFunctionBody *);

/* The refused line of an input, and then the calls that led to it. The last
 * one is the span of the diagnostic. It is empty when no call took part. */
enum {
    NL_DIAGNOSTIC_PATH = 8
};
typedef struct {
    NLSourceSpan spans[NL_DIAGNOSTIC_PATH + 1];
    size_t count;
} NLDiagnosticPath;
NLCheckStatus nl_semantic_register_function_unit_with_path(
    NLSemanticContext *, const NLSyntaxTree *const *, size_t,
    NLFunctionUnitDiagnostic *, NLDiagnosticPath *);
NLDiagnostic nl_unentered_arm_note(const NLUnenteredArms *, size_t arm);
bool nl_unentered_arms_render(FILE *, const NLSource *,
                              const NLUnenteredArms *);
bool nl_check_diagnostic_render_with_path(FILE *, const NLSource *,
                                          const NLCheckDiagnostic *,
                                          const NLDiagnosticPath *);

#endif
