#include "division_usize_internal.h"
#include "h_origin_internal.h"
#include "newlang/parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(condition)                                                     \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "line %d: %s\n", __LINE__, #condition);            \
            return false;                                                      \
        }                                                                      \
    } while (0)

typedef struct {
    NLSource *source;
    NLParser *parser;
    NLSyntaxTree *expression;
    NLSemanticContext *context;
    NLCheckedFragment *root;
} Program;

static bool prepare(Program *p, const char *file)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *tree = NULL;
    bool ok =
        nl_source_load(file, &source) == NL_SOURCE_OK &&
        nl_parser_create(source, &parser) == NL_PARSE_OK &&
        nl_parser_parse_function_unit(parser, &tree, NULL) == NL_PARSE_OK &&
        nl_semantic_create(&p->context) == NL_CHECK_OK;
    const NLSyntaxTree *units[] = {tree};
    ok = ok && nl_semantic_register_function_unit(p->context, units, 1, NULL) ==
                   NL_CHECK_OK;
    nl_syntax_tree_destroy(tree);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return ok &&
           nl_source_create("main()", 6, "p1623-entry", &p->source) ==
               NL_SOURCE_OK &&
           nl_parser_create(p->source, &p->parser) == NL_PARSE_OK &&
           nl_parser_parse_expression_fragment(p->parser, &p->expression,
                                               NULL) == NL_PARSE_OK;
}

static NLCheckStatus check(Program *p)
{
    NLCheckDiagnostic diagnostic = {0};
    const NLCheckStatus status = nl_semantic_check_expression(
        p->context, p->expression, &p->root, &diagnostic);
    printf("CHECK %d %s\n", status,
           diagnostic.diagnostic.code ? diagnostic.diagnostic.code : "-");
    return status;
}

static bool positions(const NLCheckedFragment *f, NLCheckedNodeId site,
                      const NLDivisionUsizePlan *plan,
                      const NLFunctionEntry *fn)
{
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *call = nl_checked_node_view(f, site);
    const NLCheckedNodeView *result =
        nl_checked_node_view(plan->body, plan->result);
    NLSemanticValueView returned;
    NLCheckedNodeId stored = 0;
    REQUIRE(call->argument_count == 2 && call->result_count == 1 && result &&
            result->result_count == 1 &&
            result->results[0].value == call->results[0].value &&
            nl_semantic_value_view(c, result->results[0].value, &returned) &&
            returned.type == nl_semantic_core_type(c, NL_TYPE_USIZE) &&
            nl_h_custody_body_caller(plan->body, c, &stored) == f &&
            stored == site);
    printf("RESULT %s %d %zu\n", fn->name, returned.scalar_known,
           returned.scalar_value);
    const NLSymbolId formals[] = {plan->formal, plan->second_formal};
    REQUIRE(formals[0] && formals[0] + 1 == formals[1] &&
            formals[1] <= c->binding_count);
    NLCheckedNodeId previous = site, actual = call->first_argument;
    NLValueId prior_value = 0;
    NLPlaceId prior_place = 0;
    NLIncarnationId prior_incarnation = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *arg = nl_checked_node_view(f, actual);
        const NLBindingEntry *binding = &c->bindings[formals[i] - 1];
        const NLTypeId type = fn->parameters[i];
        const bool boolean = type == nl_semantic_core_type(c, NL_TYPE_BOOL);
        NLSemanticValueView value;
        NLSemanticPlaceView place;
        REQUIRE(actual > previous && arg && arg->type == type &&
                arg->parameter_type == type && arg->result_count == 1 &&
                arg->results[0].type == type && binding->view.type == type &&
                arg->results[0].value == binding->view.value &&
                arg->results[0].value > prior_value && binding->hidden &&
                binding->view.availability == NL_CONSUMED &&
                !strcmp(binding->name, fn->body->parameter_names[i]) &&
                nl_semantic_value_view(c, binding->view.value, &value) &&
                value.type == type && value.carrier == NL_CARRIER_ENDED &&
                !value.owner_place && (!boolean || value.scalar_value <= 1) &&
                nl_semantic_place_view(c, binding->view.place, &place) &&
                place.type == type && place.independent_root &&
                place.incarnation && !place.live && !place.current_value &&
                (!i || (prior_place + 1 == binding->view.place &&
                        prior_incarnation + 1 == place.incarnation)));
        printf("POSITION %s %zu %s %d %zu node=%zu formal=%zu value=%zu "
               "place=%zu incarnation=%zu\n",
               fn->name, i, boolean ? "bool" : "usize", value.scalar_known,
               value.scalar_value, actual, formals[i], binding->view.value,
               binding->view.place, place.incarnation);
        if (!i && arg->kind == NL_CHECKED_REGISTERED_CALL) {
            REQUIRE(arg->next_argument > actual &&
                    nl_h_custody_result_valid(f, actual));
            printf("EARLY_LINK %s %zu %zu\n", fn->name, actual,
                   arg->next_argument);
        }
        previous = actual;
        prior_value = binding->view.value;
        prior_place = binding->view.place;
        prior_incarnation = place.incarnation;
        actual = arg->next_argument;
    }
    return !actual;
}

static bool trace(const NLCheckedFragment *f, bool entry)
{
    const NLSemanticContext *c = f->context;
    for (size_t i = 0; i < f->body_count; ++i) {
        const NLCheckedNodeId site = f->body_calls[i];
        NLDivisionUsizePlan plan;
        REQUIRE(nl_h_custody_result_valid(f, site) &&
                nl_quantity_usize_call_valid(f, site, &plan) &&
                (!entry || nl_h_custody_result_world_present(f, site)) &&
                plan.body == nl_checked_call_body(f, site) &&
                plan.body->context == c &&
                plan.body->body_owner == c->functions[plan.function - 1].body);
        const NLFunctionEntry *fn = &c->functions[plan.function - 1];
        printf("FUNCTION %zu %s\n", plan.function, fn->name);
        if (plan.second_formal)
            REQUIRE(positions(f, site, &plan, fn));
        for (NLCheckedNodeId j = 1; j <= plan.body->count; ++j) {
            const NLCheckedNodeView *n = nl_checked_node_view(plan.body, j);
            if (n->kind == NL_CHECKED_IF) {
                NLSemanticValueView value;
                REQUIRE(
                    n->result_count == 1 &&
                    nl_semantic_value_view(c, n->results[0].value, &value) &&
                    !value.scalar_known && !value.scalar_value);
                printf("JOIN %s Unknown\n", fn->name);
            } else if (n->kind == NL_CHECKED_BINDING) {
                const NLCheckedNodeView *init =
                    nl_checked_node_view(plan.body, n->initializer);
                if (init->type == nl_semantic_core_type(c, NL_TYPE_BOOL)) {
                    NLSemanticValueView value;
                    REQUIRE(nl_semantic_value_view(c, init->results[0].value,
                                                   &value) &&
                            value.type == init->type &&
                            value.scalar_value <= 1);
                    printf("BOOL %s %s %d %zu\n", fn->name,
                           c->bindings[n->symbol - 1].name, value.scalar_known,
                           value.scalar_value);
                }
            }
        }
        REQUIRE(trace(plan.body, false));
    }
    for (size_t i = 0; i < f->arm_count; ++i)
        REQUIRE(trace(f->arms[i].artifact, false));
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 3 || strcmp(argv[1], "trace"))
        return 2;
    Program p = {0};
    const bool ok = prepare(&p, argv[2]) && check(&p) == NL_CHECK_OK &&
                    nl_h_custody_validate(p.root) && trace(p.root, true);
    nl_checked_destroy(p.root);
    nl_syntax_tree_destroy(p.expression);
    nl_parser_destroy(p.parser);
    nl_source_destroy(p.source);
    nl_semantic_destroy(p.context);
    return ok ? 0 : 1;
}
