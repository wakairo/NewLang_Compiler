#include "semantic_check.h"

#include <stdint.h>

static const char unused[] = "struct Shelf<Item> { stamp: u8, payload: Item }\n"
                             "fn main() -> unit { unit }\n";

static const char octets[] =
    "struct Shelf<Item> { stamp: u8, payload: Item }\n"
    "fn main() -> unit {\n"
    "    let original = Shelf<u8>{payload: u8(44), stamp: u8(9)};\n"
    "    let Shelf<u8>{stamp, payload} = original;\n"
    "    let saved = payload;\n"
    "    unit\n"
    "}\n";

static const char bytes[] =
    "struct Shelf<Item> { payload: Item, stamp: u8 }\n"
    "fn main() -> unit {\n"
    "    let raw = u8(173);\n"
    "    let octet = byte(raw);\n"
    "    let original = Shelf<byte>{stamp: u8(9), payload: octet};\n"
    "    let Shelf<byte>{stamp, payload} = original;\n"
    "    let saved = payload;\n"
    "    unit\n"
    "}\n";

static const char quantities[] =
    "struct Shelf<Item> { stamp: u8, payload: Item }\n"
    "fn main() -> unit {\n"
    "    let narrow = Shelf<u8>{stamp: u8(9), payload: u8(44)};\n"
    "    let original = Shelf<usize>{payload: usize(513), stamp: u8(19)};\n"
    "    let Shelf<usize>{stamp, payload} = original;\n"
    "    let saved = payload;\n"
    "    unit\n"
    "}\n";

static const char invalid_unused[] =
    "struct Shelf<Item> { stamp: u8, payload: Missing }\n"
    "fn main() -> unit { unit }\n";

typedef struct {
    const char *name, *source;
    bool wide;
    const char *error;
} FamilyCase;

typedef struct {
    const char *name;
    size_t size, alignment;
    bool conflicts;
} Preset;

static bool register_source(NLSemanticContext *context, const char *text,
                            NLCheckStatus *status,
                            NLFunctionUnitDiagnostic *diagnostic)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *tree = NULL;
    CHECK(nl_source_create(text, strlen(text), "nominal-target-control",
                           &source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(source, &parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_function_unit(parser, &tree, NULL) == NL_PARSE_OK);
    const NLSyntaxTree *inputs[] = {tree};
    *status =
        nl_semantic_register_function_unit(context, inputs, 1, diagnostic);
    nl_syntax_tree_destroy(tree);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return true;
}

static bool same_snapshot(NLSemanticSnapshot a, NLSemanticSnapshot b)
{
    return a.types == b.types && a.bindings == b.bindings &&
           a.values == b.values && a.places == b.places &&
           a.domains == b.domains && a.scopes == b.scopes &&
           a.functions == b.functions &&
           a.last_incarnation == b.last_incarnation &&
           a.last_value_fact == b.last_value_fact &&
           a.backing_regions == b.backing_regions &&
           a.raw_intervals == b.raw_intervals && a.occurrences == b.occurrences;
}

static bool invoke(NLSemanticContext *context, NLCheckStatus expected,
                   const char *code)
{
    TestChecked checked = {0};
    CHECK(
        test_run(context, "main()", TEST_EXPRESSION, expected, code, &checked));
    if (expected == NL_CHECK_OK) {
        const NLCheckedNodeView *root = test_root(&checked);
        CHECK(root->kind == NL_CHECKED_REGISTERED_CALL && root->body_backed &&
              nl_checked_call_body(checked.artifact,
                                   nl_checked_root(checked.artifact)));
    }
    test_checked_destroy(&checked);
    return true;
}

static bool check_case(const FamilyCase *family, const Preset *preset,
                       bool report)
{
    NLSemanticContext *context = NULL;
    CHECK(nl_semantic_create(&context) == NL_CHECK_OK);
    const NLTypeId usize = nl_semantic_core_type(context, NL_TYPE_USIZE);
    if (preset->size)
        CHECK(nl_semantic_set_layout(context, usize, preset->size,
                                     preset->alignment) == NL_CHECK_OK);

    NLSemanticSnapshot before, after;
    CHECK(nl_semantic_snapshot(context, &before));
    NLFunctionUnitDiagnostic diagnostic = {0};
    NLCheckStatus status;
    CHECK(register_source(context, family->source, &status, &diagnostic));
    const char *code = diagnostic.diagnostic.diagnostic.code;
    printf("%s %s register=%d %s\n", family->name, preset->name, status,
           code ? code : "-");
    if (status == NL_CHECK_OK) {
        CHECK(invoke(context, NL_CHECK_OK, NULL));
        printf("%s %s CHECK OK\n", family->name, preset->name);
    } else {
        CHECK(nl_semantic_snapshot(context, &after) &&
              same_snapshot(before, after));
    }

    NLSemanticTypeView layout;
    CHECK(nl_semantic_type_view(context, usize, &layout) &&
          layout.layout_known == (preset->size != 0) &&
          (!layout.layout_known || (layout.size == preset->size &&
                                    layout.alignment == preset->alignment)));
    if (!report) {
        const char *expected = family->error;
        if (family->wide && preset->conflicts)
            expected = "NOMINAL-USIZE-TARGET";
        CHECK(expected ? (status == NL_CHECK_SEMANTIC_ERROR && code &&
                          strcmp(code, expected) == 0)
                       : status == NL_CHECK_OK);
        if (family->wide && preset->conflicts) {
            CHECK(register_source(context, octets, &status, NULL) &&
                  status == NL_CHECK_OK && invoke(context, NL_CHECK_OK, NULL));
            puts("same-context narrow retry OK");
        }
    }
    nl_semantic_destroy(context);
    return true;
}

static bool late_conflict(const Preset *preset)
{
    NLSemanticContext *context = NULL;
    CHECK(nl_semantic_create(&context) == NL_CHECK_OK);
    NLCheckStatus status;
    CHECK(register_source(context, quantities, &status, NULL) &&
          status == NL_CHECK_OK && invoke(context, NL_CHECK_OK, NULL));
    CHECK(nl_semantic_set_layout(
              context, nl_semantic_core_type(context, NL_TYPE_USIZE),
              preset->size, preset->alignment) == NL_CHECK_OK);
    NLSemanticSnapshot before, after;
    CHECK(nl_semantic_snapshot(context, &before) &&
          invoke(context, NL_CHECK_SEMANTIC_ERROR, "NOMINAL-USIZE-TARGET") &&
          nl_semantic_snapshot(context, &after) &&
          same_snapshot(before, after));
    printf("wide %s after registration CHECK refused; rollback verified\n",
           preset->name);
    nl_semantic_destroy(context);
    return true;
}

int main(int argc, char **argv)
{
    const bool report = argc == 2 && strcmp(argv[1], "report") == 0;
    if (argc != 1 && !report)
        return 1;
    const FamilyCase cases[] = {
        {"unused", unused, false, NULL},
        {"u8", octets, false, NULL},
        {"byte", bytes, false, NULL},
        {"mixed-usize", quantities, true, NULL},
        {"invalid-unused", invalid_unused, false, "P3-UNKNOWN-TYPE"},
    };
    const size_t size = sizeof(size_t), alignment = _Alignof(size_t);
    const Preset presets[] = {
        {"unset", 0, 0, false},
        {"native", size, alignment, false},
        {"wrong-size", size * 2, alignment, true},
        {"wrong-alignment", size, alignment == 1 ? 2 : 1, true},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        for (size_t j = 0; j < sizeof(presets) / sizeof(presets[0]); ++j)
            if (!check_case(&cases[i], &presets[j], report))
                return 1;
    return !report &&
           !(late_conflict(&presets[2]) && late_conflict(&presets[3]));
}
