#ifndef NEWLANG_FUNCTION_BODY_INTERNAL_H
#define NEWLANG_FUNCTION_BODY_INTERNAL_H

#include "semantic_internal.h"

/* Retain the actual body in the same unpublished signature transaction. */
NLCheckStatus nl_sem_register_source_function(NLSemanticContext *, const char *,
                                              const NLTypeId *, size_t,
                                              NLTypeId, NLFunctionBody *);

#endif
