#ifndef NEWLANG_FUNCTION_BODY_INTERNAL_H
#define NEWLANG_FUNCTION_BODY_INTERNAL_H

#include "semantic_internal.h"

/* Retain the actual body in the same unpublished signature transaction. */
NLCheckStatus nl_sem_register_source_function(NLSemanticContext *, const char *,
                                              const NLTypeId *, size_t,
                                              NLTypeId, NLFunctionBody *);

/* The optional cause is a span in the same input as the call diagnostic.
 * An empty span leaves the original diagnostic location intact. */
NLCheckStatus nl_semantic_register_function_unit_with_cause(
    NLSemanticContext *, const NLSyntaxTree *const *, size_t,
    NLFunctionUnitDiagnostic *, NLSourceSpan *cause);
bool nl_check_diagnostic_render_with_cause(FILE *, const NLSource *,
                                           const NLCheckDiagnostic *,
                                           NLSourceSpan cause);

#endif
