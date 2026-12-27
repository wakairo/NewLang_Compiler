"""Project the current block operand case without rewriting frozen tests."""
from pathlib import Path
import re
import sys

root = Path(sys.argv[1])
for name, operator, kind in (
    ('p504_current', '==', 'EQUALITY'),
    ('p603_current_v3', '<', 'LESS_THAN'),
):
    old = (root / (name + '_trial9.c')).read_text()
    exercise = '{usize(2)}' + operator + 'usize(2)'
    marker = '    const char *rejected[] = {'
    assert old.count(marker) == old.count('"' + exercise + '"') == 1
    current, count = re.subn(r',\s*' + re.escape(f'"{exercise}"') + r'(?=\};)', '', old)
    assert count == 1
    positive = f'''    source = NULL;
    syntax = NULL;
    CHECK(tree("{exercise}", false, &source, &syntax));
    v = nl_syntax_node_view(nl_syntax_tree_root(syntax));
    CHECK(v && v->kind == NL_SYNTAX_USIZE_{kind});
    left = nl_syntax_node_view(v->data.equality.left);
    right = nl_syntax_node_view(v->data.equality.right);
    CHECK(left && right && left->kind == NL_SYNTAX_BLOCK &&
          right->kind == NL_SYNTAX_USIZE_LITERAL);
    nl_syntax_tree_destroy(syntax);
    nl_source_destroy(source);
'''
    # A computation binds before a comparison (#2560).
    current, count = re.subn(r',\s*' + re.escape(f'"a+ b{operator}c"'), '', current)
    assert count == 1
    (root / (name + '_integer.c')).write_text(current.replace(marker, positive + marker))
