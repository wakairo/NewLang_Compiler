/* Reuse P's source loader and host wrappers; no new proof or fault engine. */
#define NEWLANG_TEST_ORDINARY
#include "../p1463/program.h"
#include "../support/owner_call.h"

static NLCheckedNodeView *prefix_read, *terminal;
static void locate(NLCheckedFragment *f)
{
    for (size_t i = 1; i <= f->count; ++i) {
        NLCheckedNodeView *n = &f->nodes[i - 1];
        if (!prefix_read && n->kind == NL_CHECKED_FIELD_READ)
            prefix_read = n;
        if (owner_call(f, i).present) {
            const NLCheckedNodeView *pointer =
                nl_checked_node_view(f, n->first_argument);
            const NLCheckedNodeView *allocation =
                nl_checked_node_view(f, pointer->next_argument);
            terminal = &f->nodes[allocation->next_argument - 1];
        }
        NLCheckedFragment *body =
            (NLCheckedFragment *)nl_checked_call_body(f, i);
        if (body)
            locate(body);
        if (n->kind == NL_CHECKED_MATCH)
            for (size_t a = 0; a < n->item_count; ++a)
                locate((NLCheckedFragment *)nl_checked_match_arm(f, i, a));
    }
}
static bool attacks(const char *path)
{
    Program p = {0}, foreign = {0};
    CHECK(ready(path, &p) && actual(&p) && ready(path, &foreign) &&
          actual(&foreign));
    locate(p.artifact);
    CHECK(prefix_read && terminal);
    NLCheckedNodeView saved = *prefix_read;
    prefix_read->field.child_fact = 0;
    bool bad = refused(&p, "prefix current fact");
    *prefix_read = saved;
    CHECK(bad && proved(&p));
    prefix_read->results[0].value = 0;
    bad = refused(&p, "prefix Copy result");
    *prefix_read = saved;
    CHECK(bad && proved(&p));
    struct NLHOriginOwner *origin = p.artifact->h_origin;
    p.artifact->h_origin = foreign.artifact->h_origin;
    bad = refused(&p, "foreign authentic origin world");
    p.artifact->h_origin = origin;
    CHECK(bad && proved(&p));
    saved = *terminal;
    terminal->results[0].value = 0;
    bad = refused(&p, "terminal original Domain");
    *terminal = saved;
    CHECK(bad && proved(&p));
    printf("P1529 four isolated artifact negatives / pristine retries PASS\n");
    destroy(&foreign);
    destroy(&p);
    return true;
}
int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "attack"))
        return attacks(argv[2]) ? 0 : 1;
    return 2;
}
