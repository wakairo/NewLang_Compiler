"""Add the current p603 parser case to the frozen v2 projection."""
from pathlib import Path
import sys

output = Path(sys.argv[1])
current = (output / 'p603_current.c').read_text()
old = '"a<=b",'
anchor = '    const char *rejected[] = {'
assert current.count(old) == current.count(anchor) == 1
positive = '''    source = NULL;
    syntax = NULL;
    CHECK(tree("a<=b", false, &source, &syntax));
    v = nl_syntax_node_view(nl_syntax_tree_root(syntax));
    CHECK(v && v->kind == NL_SYNTAX_USIZE_ORDERING &&
          v->span.start_byte == 0 && v->span.end_byte == 4);
    left = nl_syntax_node_view(v->data.equality.left);
    right = nl_syntax_node_view(v->data.equality.right);
    CHECK(left && right && left->kind == NL_SYNTAX_EXPR_NAME &&
          right->kind == NL_SYNTAX_EXPR_NAME && left->span.start_byte == 0 &&
          left->span.end_byte == 1 && right->span.start_byte == 3 &&
          right->span.end_byte == 4);
    CHECK(nl_source_view(source, v->data.equality.operator_span, &op) &&
          op.length == 2 && memcmp(op.bytes, "<=", 2) == 0);
    nl_syntax_tree_destroy(syntax);
    nl_source_destroy(source);
'''
current = current.replace(old, '"a< =b",', 1).replace(anchor, positive + anchor, 1)
(output / 'p603_current_v3.c').write_text(current)
