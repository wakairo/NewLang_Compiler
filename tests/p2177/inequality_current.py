"""Move the selected != token into the current parser projections."""

from pathlib import Path
import sys


positive = """    source = NULL;
    syntax = NULL;
    CHECK(tree("a!=b", false, &source, &syntax));
    v = nl_syntax_node_view(nl_syntax_tree_root(syntax));
    CHECK(v && v->kind == NL_SYNTAX_ADDR_INEQUALITY &&
          v->span.start_byte == 0 && v->span.end_byte == 4);
    left = nl_syntax_node_view(v->data.equality.left);
    right = nl_syntax_node_view(v->data.equality.right);
    CHECK(left && right && left->kind == NL_SYNTAX_EXPR_NAME &&
          right->kind == NL_SYNTAX_EXPR_NAME && left->span.end_byte == 1 &&
          right->span.start_byte == 3);
    CHECK(nl_source_view(source, v->data.equality.operator_span, &op) &&
          op.length == 2 && memcmp(op.bytes, "!=", 2) == 0);
    nl_syntax_tree_destroy(syntax);
    nl_source_destroy(source);
"""

directory = Path(sys.argv[1])
for filename in ("p603_current_v3", "p504_current"):
    current = (directory / (filename + ".c")).read_text()
    anchor = "    const char *rejected[] = {"
    assert current.count('"a!=b",') == current.count(anchor) == 1
    current = current.replace('"a!=b",', '"a! =b",', 1)
    (directory / (filename + "_trial9.c")).write_text(
        current.replace(anchor, positive + anchor, 1)
    )
