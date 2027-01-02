/* The source loader and the host faults that p1507, p1517, p1529 and
 * p2567 share. */
#ifndef P1463_PROGRAM_H
#define P1463_PROGRAM_H
#include "copy_body_internal.h"
#include "h_origin_internal.h"
#include "newlang/parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef NEWLANG_TEST_ORDINARY
#include "../support/ordinary_reading.h"
#endif

#define CHECK(x)                                                               \
    do {                                                                       \
        if (!(x)) {                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);            \
            return false;                                                      \
        }                                                                      \
    } while (0)
typedef struct {
    NLSource *source, *call_source;
    NLParser *parser, *call_parser;
    NLSyntaxTree *unit, *call;
    NLSemanticContext *context;
    NLCheckedFragment *artifact;
} Program;
static unsigned fault;
static size_t hits;
static const NLSemanticContext *clone_target;
static bool selected_clone, in_seal;
static size_t seal_left; /* mallocs of the seal before the failed one */
void *__real_malloc(size_t);
void *__real_realloc(void *, size_t);
NLCheckStatus __real_nl_sem_clone(const NLSemanticContext *,
                                  NLSemanticContext **);
void *__wrap_malloc(size_t size)
{
    if (fault == 2 && selected_clone && !hits) {
        ++hits;
        return NULL;
    }
    if (fault == 4 && in_seal && !hits && !seal_left--) {
        ++hits;
        return NULL;
    }
    return __real_malloc(size);
}
void *__wrap_realloc(void *p, size_t size)
{
    if (fault == 1 && !hits) {
        ++hits;
        return NULL;
    }
    return __real_realloc(p, size);
}
NLCheckStatus __wrap_nl_sem_clone(const NLSemanticContext *c,
                                  NLSemanticContext **out)
{
    bool saved = selected_clone;
    selected_clone = fault == 2 && c == clone_target;
    NLCheckStatus status = __real_nl_sem_clone(c, out);
    selected_clone = saved;
    return status;
}
static void destroy(Program *p)
{
    nl_checked_destroy(p->artifact);
    nl_syntax_tree_destroy(p->call);
    nl_parser_destroy(p->call_parser);
    nl_source_destroy(p->call_source);
    nl_semantic_destroy(p->context);
    nl_syntax_tree_destroy(p->unit);
    nl_parser_destroy(p->parser);
    nl_source_destroy(p->source);
    *p = (Program){0};
}
static bool load(const char *path, Program *p)
{
    CHECK(nl_source_load(path, &p->source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(p->source, &p->parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_function_unit(p->parser, &p->unit, NULL) ==
          NL_PARSE_OK);
    CHECK(nl_semantic_create(&p->context) == NL_CHECK_OK);
#ifdef NEWLANG_TEST_ORDINARY
    ordinary_reading(p->context, p->unit);
#endif
    CHECK(nl_source_create("main()", 6, "p1463-actual", &p->call_source) ==
          NL_SOURCE_OK);
    CHECK(nl_parser_create(p->call_source, &p->call_parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_expression_fragment(p->call_parser, &p->call, NULL) ==
          NL_PARSE_OK);
    return true;
}
static NLCheckStatus define(Program *p, NLFunctionUnitDiagnostic *d)
{
    const NLSyntaxTree *units[] = {p->unit};
    return nl_semantic_register_function_unit(p->context, units, 1, d);
}
static bool ready(const char *path, Program *p)
{
    CHECK(load(path, p));
    NLFunctionUnitDiagnostic d = {0};
    NLCheckStatus s = define(p, &d);
    printf("definition status=%d code=%s\n", (int)s,
           d.diagnostic.diagnostic.code ? d.diagnostic.diagnostic.code
                                        : "none");
    CHECK(s == NL_CHECK_OK);
    return true;
}
static inline bool actual(Program *p)
{
    NLCheckDiagnostic d = {0};
    NLCheckStatus s =
        nl_semantic_check_expression(p->context, p->call, &p->artifact, &d);
    printf("actual status=%d code=%s\n", (int)s,
           d.diagnostic.code ? d.diagnostic.code : "none");
    CHECK(s == NL_CHECK_OK && p->artifact);
    CHECK(nl_checked_proof_class(p->artifact) == NL_CHECKED_MACHINE_PROVED);
    CHECK(nl_h_custody_result_valid(p->artifact, nl_checked_root(p->artifact)));
    CHECK(nl_h_origin_validate(p->artifact));
    return true;
}
static bool proved(const Program *p)
{
    CHECK(nl_checked_proof_class(p->artifact) == NL_CHECKED_MACHINE_PROVED);
    return true;
}
static inline bool refused(const Program *p, const char *label)
{
    const NLCheckedProofClass kind = nl_checked_proof_class(p->artifact);
    printf("tamper %s public-proof=%d\n", label, (int)kind);
    CHECK(kind == NL_CHECKED_PROOF_INVALID);
    return true;
}
#endif
