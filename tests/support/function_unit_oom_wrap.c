/* The frozen harness owns the public registration wrapper and the
 * allocation-failure state. Observe the path-reporting entry in the
 * same translation unit so both paths use the same phase and status. */
#include NL_TEST_OOM_HARNESS

NLCheckStatus __real_nl_semantic_register_function_unit_with_path(
    NLSemanticContext *, const NLSyntaxTree *const *, size_t,
    NLFunctionUnitDiagnostic *, NLDiagnosticPath *);

NLCheckStatus __wrap_nl_semantic_register_function_unit_with_path(
    NLSemanticContext *context, const NLSyntaxTree *const *inputs, size_t count,
    NLFunctionUnitDiagnostic *diagnostic, NLDiagnosticPath *path)
{
    const int previous = phase;
    phase = 2;
    const NLCheckStatus status =
        __real_nl_semantic_register_function_unit_with_path(
            context, inputs, count, diagnostic, path);
    if (NL_TEST_REGISTRATION_FAULT_REACHED && fault_phase == 2)
        fault_status = (int)status;
    phase = previous;
    return status;
}
