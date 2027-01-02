#include "h_origin_internal.h"
#include <stdlib.h>
#include <string.h>

static NLCheckStatus relation_error(NLCheckDiagnostic *out,
                                    NLCheckStatus status, NLSourceSpan span,
                                    const char *code, const char *message)
{
    if (out != NULL)
        *out = (NLCheckDiagnostic){
            .diagnostic = {NL_DIAG_ERROR,
                           status == NL_CHECK_ANALYSIS_PRECISION_LIMIT
                               ? "precision"
                               : "semantic",
                           code, message, NULL, NULL, 0},
            .span = span};
    return status;
}

NLCheckStatus nl_owner_package_relations(const NLSemanticContext *c,
                                         const NLValueId *values,
                                         NLTypeId target, NLValueId aggregate,
                                         NLSourceSpan span,
                                         NLCheckDiagnostic *diagnostic)
{
    if (!c || !values || !target || target > c->type_count)
        return NL_CHECK_INTERNAL_ERROR;
    /* Without a Domain of its own, the package shares one from outside. */
    const bool shared = values[2] == 0;
    for (size_t i = 0; i < (shared ? 2 : 3); ++i) {
        if (values[i] == 0 || values[i] > c->value_count)
            return NL_CHECK_INTERNAL_ERROR;
        if (c->values[values[i] - 1].dependencies != NL_DEPENDENCY_FREE ||
            c->values[values[i] - 1].value_dependency_count != 0)
            return relation_error(diagnostic, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
                                  span, "P193-CALL-DEPENDENCY",
                                  "input dependency proof is incomplete");
    }
    const NLSemanticValueView p = c->values[values[0] - 1],
                              a = c->values[values[1] - 1],
                              domain = shared ? (NLSemanticValueView){0}
                                              : c->values[values[2] - 1];
    if (p.reference_count != 0 ||
        p.reference.provenance == NL_PROVENANCE_UNKNOWN) {
        return relation_error(diagnostic, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
                              span, "P193-CALL-ROOT-PRECISION",
                              "unknown root origin cannot discharge entry");
    }
    const NLReferenceFacts f = p.reference;
    if (f.provenance != NL_PROVENANCE_VALID || f.place == 0 ||
        f.place > c->place_count || !nl_fixed_live(c, f.place) ||
        c->places[f.place - 1].incarnation != f.incarnation)
        return relation_error(diagnostic, NL_CHECK_SEMANTIC_ERROR, span,
                              "P193-CALL-ROOT",
                              "pointer origin is not current");
    const NLSemanticPlaceView root = c->places[f.place - 1];
    const NLSemanticTypeView h = c->types[target - 1].view;
    /* A variable has no allocation. Of another root, this may be unknown. */
    if (root.type == target && root.independent_root && root.parent_sum == 0 &&
        root.placement.region == 0 && !root.implicit_local)
        return relation_error(
            diagnostic, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
            "P193-CALL-ROOT-PRECISION",
            "the allocation that the root is in is unknown here");
    if (root.type != target || !root.independent_root || root.parent_sum != 0 ||
        root.parent_aggregate != 0 || root.placement.region == 0 ||
        root.placement.region > c->region_count || !h.layout_known ||
        !h.is_discardable || root.current_value == 0 || !f.readable ||
        f.occurrence_dependency != 0) {
        return relation_error(
            diagnostic, NL_CHECK_SEMANTIC_ERROR, span, "P193-CALL-ROOT",
            "entry requires the current complete allocated H root");
    }
    const NLDomainId governor = shared ? root.governing_domain : domain.domain;
    if (governor == 0 || governor > c->domain_count ||
        !c->domains[governor - 1].live ||
        (!shared && c->domains[governor - 1].value != values[2]) ||
        root.governing_domain != governor) {
        return relation_error(
            diagnostic, NL_CHECK_SEMANTIC_ERROR, span, "P193-CALL-DOMAIN",
            "input LifetimeDomain does not govern the pointer's root");
    }
    if (a.allocation_region != root.placement.region) {
        return relation_error(
            diagnostic, NL_CHECK_SEMANTIC_ERROR, span, "P193-CALL-BACKING",
            "input Allocation does not own the root's BackingRegion");
    }
    const NLSemanticBackingView r = c->regions[root.placement.region - 1].view;
    const NLValueCarrier carrier =
        aggregate ? NL_CARRIER_AGGREGATE : NL_CARRIER_LOOSE;
    if (!r.live || !r.ordinary_read || !r.ordinary_write ||
        root.placement.start != 0 || root.placement.length != h.size ||
        root.placement.length != r.size || h.alignment == 0 ||
        r.alignment < h.alignment || a.carrier != carrier ||
        (!shared && domain.carrier != carrier) ||
        (aggregate && (p.carrier != carrier || p.aggregate_owner != aggregate ||
                       a.aggregate_owner != aggregate ||
                       (!shared && domain.aggregate_owner != aggregate)))) {
        return relation_error(
            diagnostic, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
            "P193-CALL-RECOVERY",
            "full original range/authority recovery unproved");
    }
    return NL_CHECK_OK;
}
