#ifndef NL_TEST_FUNCTION_UNIT_OOM_WRAP_H
#define NL_TEST_FUNCTION_UNIT_OOM_WRAP_H

#include "../../src/function_body_internal.h"

/* Include in a fault-injection harness after its phase state. The harness
 * supplies NL_TEST_REGISTRATION_FAULT_REACHED as its allocation-hit flag. */
enum {
    REGISTRATION_PHASE = 2
};

static int enter_registration_phase(void)
{
    const int previous = phase;
    phase = REGISTRATION_PHASE;
    return previous;
}

static NLCheckStatus leave_registration_phase(int previous,
                                              NLCheckStatus status)
{
    if (NL_TEST_REGISTRATION_FAULT_REACHED && fault_phase == REGISTRATION_PHASE)
        fault_status = (int)status;
    phase = previous;
    return status;
}

NLCheckStatus
__real_nl_semantic_register_function_unit(NLSemanticContext *,
                                          const NLSyntaxTree *const *, size_t,
                                          NLFunctionUnitDiagnostic *);
NLCheckStatus __real_nl_semantic_register_function_unit_with_cause(
    NLSemanticContext *, const NLSyntaxTree *const *, size_t,
    NLFunctionUnitDiagnostic *, NLSourceSpan *);

NLCheckStatus __wrap_nl_semantic_register_function_unit(
    NLSemanticContext *context, const NLSyntaxTree *const *inputs, size_t count,
    NLFunctionUnitDiagnostic *diagnostic)
{
    const int previous = enter_registration_phase();
    const NLCheckStatus status = __real_nl_semantic_register_function_unit(
        context, inputs, count, diagnostic);
    return leave_registration_phase(previous, status);
}

NLCheckStatus __wrap_nl_semantic_register_function_unit_with_cause(
    NLSemanticContext *context, const NLSyntaxTree *const *inputs, size_t count,
    NLFunctionUnitDiagnostic *diagnostic, NLSourceSpan *cause)
{
    const int previous = enter_registration_phase();
    const NLCheckStatus status =
        __real_nl_semantic_register_function_unit_with_cause(
            context, inputs, count, diagnostic, cause);
    return leave_registration_phase(previous, status);
}

#endif
