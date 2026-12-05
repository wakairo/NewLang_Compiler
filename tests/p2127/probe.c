#define main p2127_cli_main
#include "../../src/main.c"
#undef main

#include "../support/node_checked.h"
#include <dirent.h>

void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);

static bool inject;
static size_t calls, fail_at, hits;

static bool fail_allocation(void)
{
    if (inject && calls++ == fail_at) {
        ++hits;
        return true;
    }
    return false;
}

void *__wrap_malloc(size_t size)
{
    return fail_allocation() ? NULL : __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size)
{
    return fail_allocation() ? NULL : __real_calloc(count, size);
}

void *__wrap_realloc(void *old, size_t size)
{
    return fail_allocation() ? NULL : __real_realloc(old, size);
}

static const char *scalar_name(const NLSemanticContext *c, NLTypeId type)
{
    if (type == nl_semantic_core_type(c, NL_TYPE_USIZE))
        return "usize";
    if (type == nl_semantic_core_type(c, NL_TYPE_U8))
        return "u8";
    if (type == nl_semantic_core_type(c, NL_TYPE_BYTE))
        return "byte";
    return NULL;
}

static bool qualify(const TestNode *input, V0Program *program)
{
    const NLCheckedNodeId root = nl_checked_root(input->entry);
    const NLCheckedNodeView *entry = nl_checked_node_view(input->entry, root);
    *program = (V0Program){
        .unit = nl_semantic_unit_type(input->context),
        .u8 = nl_semantic_core_type(input->context, NL_TYPE_U8),
        .entry_function = entry->function,
    };
    return nominal_c17_main(input->entry, root, program);
}

static bool report_original(const NLCheckedFragment *body,
                            const NLCheckedNodeView *binding,
                            const NLCheckedNodeView *aggregate)
{
    const NLSemanticContext *c = nl_checked_context(body);
    NLSemanticBindingView bound;
    NLSemanticPlaceView parent;
    NLSemanticValueView actual;
    NLNominalLayout layout;
    CHECK(nl_semantic_binding_view(c, binding->symbol, &bound) &&
          nl_semantic_place_view(c, bound.place, &parent) &&
          parent.independent_root && parent.incarnation &&
          bound.value == aggregate->results[0].value &&
          nl_semantic_value_view(c, bound.value, &actual) &&
          nominal_c17_type(c, bound.type, &layout));
    const char *arg = scalar_name(c, c->types[bound.type - 1].nominal_argument);
    CHECK(arg);
    printf("original %zu %zu %zu %zu %zu %zu %s\n", bound.type, binding->symbol,
           bound.place, bound.value, layout.size, layout.alignment, arg);
    for (NLCheckedNodeId id = aggregate->first_argument; id;) {
        const NLCheckedNodeView *field = nl_checked_node_view(body, id);
        const NLCheckedNodeView *value =
            nl_checked_node_view(body, field->initializer);
        const size_t index = field->field_index;
        NLSemanticValueView member;
        CHECK(nl_semantic_value_view(c, actual.fields[index], &member) &&
              member.scalar_known &&
              actual.fields[index] == value->results[0].value);
        NLPlaceId child = 0;
        for (NLPlaceId j = 1; j <= c->place_count; ++j) {
            const NLSemanticPlaceView *view = &c->places[j - 1];
            if (view->parent_aggregate == bound.place &&
                view->parent_incarnation == parent.incarnation &&
                view->parent_field_index == index &&
                view->type == member.type) {
                CHECK(!child);
                child = j;
            }
        }
        const char *name = scalar_name(c, member.type);
        CHECK(child && name);
        printf("field %zu %zu %s %zu %zu %zu\n", index, id, name,
               member.scalar_value, child, layout.field_offsets[index]);
        id = field->next_argument;
    }
    return true;
}

static bool report_pattern(const NLCheckedFragment *body, NLCheckedNodeId node,
                           const NLCheckedNodeView *binding,
                           const NLCheckedNodeView *rhs)
{
    const NLSemanticContext *c = nl_checked_context(body);
    NLSemanticBindingView original;
    NLSemanticValueView package;
    CHECK(nl_semantic_binding_view(c, rhs->symbol, &original) &&
          original.value != rhs->results[0].value &&
          nl_semantic_value_view(c, rhs->results[0].value, &package));
    printf("pattern %zu %zu %zu %zu %zu\n", node, rhs->symbol, rhs->type,
           original.value, rhs->results[0].value);
    for (NLCheckedNodeId id = binding->first_argument; id;) {
        const NLCheckedNodeView *receiver = nl_checked_node_view(body, id);
        NLSemanticBindingView bound;
        NLSemanticValueView value;
        CHECK(nl_semantic_binding_view(c, receiver->symbol, &bound) &&
              bound.value == package.fields[receiver->field_index] &&
              nl_semantic_value_view(c, bound.value, &value) &&
              value.scalar_known);
        const char *name = scalar_name(c, value.type);
        CHECK(name);
        printf("receiver %zu %zu %s %zu\n", receiver->field_index,
               receiver->symbol, name, value.scalar_value);
        id = receiver->next_argument;
    }
    return true;
}

static bool report_copy(const NLCheckedFragment *body,
                        const NLCheckedNodeView *binding,
                        const NLCheckedNodeView *rhs)
{
    const NLSemanticContext *c = nl_checked_context(body);
    NLSemanticBindingView from, to;
    NLSemanticValueView copy, source;
    CHECK(nl_semantic_binding_view(c, rhs->symbol, &from) &&
          nl_semantic_binding_view(c, binding->symbol, &to) &&
          from.place != to.place && from.value != to.value &&
          to.value == rhs->results[0].value &&
          nl_semantic_value_view(c, from.value, &source) &&
          nl_semantic_value_view(c, to.value, &copy) && copy.scalar_known &&
          source.scalar_known && copy.type == source.type &&
          copy.scalar_value == source.scalar_value);
    const char *name = scalar_name(c, copy.type);
    CHECK(name);
    printf("copy %zu %zu %s %zu\n", rhs->symbol, binding->symbol, name,
           copy.scalar_value);
    return true;
}

static bool observe(const char *path)
{
    TestNode input = {0};
    CHECK(node_checked_load(path, &input));
    V0Program program;
    CHECK(qualify(&input, &program) && program.uses_usize);
    const NLCheckedFragment *body = program.nominal_body;
    const NLSemanticContext *c = nl_checked_context(body);
    const NLNominalUsizeTarget *target = nl_nominal_usize_target(c);
    CHECK(target && target == nl_nominal_usize_target(input.context));
    printf("target %zu %zu %zu\n", target->size, target->alignment,
           target->maximum);
    const NLCheckedNodeView *root =
        nl_checked_node_view(body, nl_checked_root(body));
    for (NLCheckedNodeId id = root->first_item; id;) {
        const NLCheckedNodeView *binding = nl_checked_node_view(body, id);
        const NLCheckedNodeView *rhs =
            nl_checked_node_view(body, binding->initializer);
        if (rhs->kind == NL_CHECKED_AGGREGATE)
            CHECK(report_original(body, binding, rhs));
        else if (binding->kind == NL_CHECKED_AGGREGATE_BINDING)
            CHECK(report_pattern(body, id, binding, rhs));
        else if (rhs->kind == NL_CHECKED_IDENTIFIER)
            CHECK(report_copy(body, binding, rhs));
        id = binding->next_item;
    }
    node_checked_destroy(&input);
    return true;
}

/* Perturb one private view at a time on a real, sealed input, and restore
 * the exact bytes before the next observation. */
static bool identity(const char *path)
{
    TestNode input = {0};
    CHECK(node_checked_load(path, &input));
    V0Program program;
    CHECK(qualify(&input, &program));
    NLCheckedFragment *body = (NLCheckedFragment *)program.nominal_body;
    const NLCheckedNodeView *block =
        nl_checked_node_view(body, nl_checked_root(body));
    const NLCheckedNodeView *pattern = NULL, *first = NULL, *second = NULL;
    for (NLCheckedNodeId node = block->first_item; node;) {
        const NLCheckedNodeView *view = nl_checked_node_view(body, node);
        const NLCheckedNodeView *init =
            nl_checked_node_view(body, view->initializer);
        if (view->kind == NL_CHECKED_AGGREGATE_BINDING)
            pattern = view;
        else if (init->kind == NL_CHECKED_AGGREGATE) {
            if (!first)
                first = view;
            else
                second = view;
        }
        node = view->next_item;
    }
    CHECK(first && second && pattern);
    NLCheckedNodeView *rhs = &body->nodes[pattern->initializer - 1];
    CHECK(rhs->symbol == first->symbol);
    const NLCheckedNodeView *other =
        nl_checked_node_view(body, second->initializer);
    CHECK(other->type == rhs->type && first->symbol != second->symbol);
    rhs->symbol = second->symbol;
    const bool wrong_original = qualify(&input, &program);
    rhs->symbol = first->symbol;
    CHECK(!wrong_original && qualify(&input, &program));

    NLCheckedNodeView *member = &body->nodes[other->first_argument - 1];
    const size_t index = member->field_index;
    member->field_index = 1 - index;
    const bool wrong_index = qualify(&input, &program);
    member->field_index = index;
    CHECK(!wrong_index && qualify(&input, &program));

    NLNominalFamily *family = body->context->nominal_family;
    const size_t alignment = family->usize_target.alignment;
    family->usize_target.alignment = 0;
    const bool missing_target = qualify(&input, &program);
    family->usize_target.alignment = alignment;
    CHECK(!missing_target && qualify(&input, &program));
    puts("sealed BODY refuses same-value foreign original, wrong field index, "
         "and missing target");
    node_checked_destroy(&input);
    return true;
}

static bool no_staging_file(const char *folder)
{
    DIR *dir = opendir(folder);
    CHECK(dir);
    bool clean = true;
    for (struct dirent *file = readdir(dir); file; file = readdir(dir))
        if (strstr(file->d_name, ".tmp."))
            clean = false;
    return closedir(dir) == 0 && clean;
}

static bool named_faults(const char *source, const char *folder,
                         const char *out)
{
    inject = true;
    fail_at = SIZE_MAX;
    const int measured = emit_c17_to(out, source);
    inject = false;
    const size_t count = calls;
    CHECK(measured == 0 && count > 2 && no_staging_file(folder));

    static const char saved[] = "prior verified output\n";
    FILE *stream = fopen(out, "wb");
    CHECK(stream && fputs(saved, stream) >= 0 && fclose(stream) == 0);
    struct stat before, after;
    CHECK(stat(out, &before) == 0);
    for (size_t position = 0; position < count; ++position) {
        calls = hits = 0;
        fail_at = position;
        inject = true;
        const int status = emit_c17_to(out, source);
        inject = false;
        CHECK(status != 0 && hits == 1 && stat(out, &after) == 0 &&
              before.st_ino == after.st_ino &&
              before.st_mtim.tv_sec == after.st_mtim.tv_sec &&
              before.st_mtim.tv_nsec == after.st_mtim.tv_nsec &&
              before.st_ctim.tv_sec == after.st_ctim.tv_sec &&
              before.st_ctim.tv_nsec == after.st_ctim.tv_nsec);
        char bytes[sizeof(saved)];
        stream = fopen(out, "rb");
        const size_t read = stream ? fread(bytes, 1, sizeof(bytes), stream) : 0;
        CHECK(stream && fclose(stream) == 0 && read == sizeof(saved) - 1 &&
              memcmp(bytes, saved, read) == 0 && no_staging_file(folder));
    }
    CHECK(emit_c17_to(out, source) == 0 && no_staging_file(folder));
    printf(
        "named output allocation failures %zu; file, metadata and retry PASS\n",
        count);
    return true;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "abi") == 0) {
        printf("%zu %zu %zu\n", sizeof(size_t), _Alignof(size_t), SIZE_MAX);
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "observe") == 0)
        return observe(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "identity") == 0)
        return identity(argv[2]) ? 0 : 1;
    if (argc == 5 && strcmp(argv[1], "named-faults") == 0)
        return named_faults(argv[2], argv[3], argv[4]) ? 0 : 1;
    return 1;
}
