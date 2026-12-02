"""Project current parser and precision expectations from the hashed originals."""
from pathlib import Path
import hashlib
import sys

PINS = {
    'p504': '6fc73c22f544e4d66d1eaf8d6526868cf7bb15d76ea2ab93f1bae880987e4e79',
    'p603': 'dba648f261a0ae2415c0ccb0e0bc0070399b9ee1dcb52fad5c97fe1b7fa0e040',
}


def p603_parser_current(text):
    old = '"a<=b",'
    anchor = '    const char *rejected[] = {'
    assert text.count(old) == text.count(anchor) == 1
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
    return text.replace(old, '"a< =b",', 1).replace(anchor, positive + anchor, 1)


root, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
for name, digest in PINS.items():
    old = root/'tests'/name/('equality_test.c' if name == 'p504' else 'comparison_test.c')
    raw = old.read_bytes()
    assert hashlib.sha256(raw).hexdigest() == digest, old
    code = 'USIZE-EQUALITY-PRECISION' if name == 'p504' else 'USIZE-LESS-THAN-PRECISION'
    before = '''    CHECK(nl_semantic_register_function_unit(c, inputs, 1, &d) ==
          NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    CHECK(strcmp(d.diagnostic.diagnostic.code, "'''+code+'''") ==
              0 &&
          test_unchanged(c, &before));'''
    assert raw.decode().count(before) == 1
    after = '''    CHECK(nl_semantic_register_function_unit(c, inputs, 1, &d) ==
          NL_CHECK_OK);
    NLSource *call_source = NULL;
    NLParser *call_parser = NULL;
    NLSyntaxTree *call_tree = NULL;
    NLCheckedFragment *call_owned = NULL;
    const char *call_text = "same(usize(2),usize(3))";
    CHECK(nl_source_create(call_text, strlen(call_text),
                           "P1117-current-legacy", &call_source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(call_source, &call_parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_source_fragment(call_parser, &call_tree, NULL) ==
          NL_PARSE_OK);
    CHECK(nl_semantic_check_expression(c, call_tree, &call_owned, NULL) ==
          NL_CHECK_OK);
    const NLCheckedNodeView *actual =
        nl_checked_node_view(call_owned, nl_checked_root(call_owned));
    NLSemanticValueView value;
    CHECK(actual && actual->result_count == 1 &&
          actual->type == nl_semantic_core_type(c, NL_TYPE_BOOL) &&
          nl_semantic_value_view(c, actual->results[0].value, &value) &&
          value.scalar_known && value.scalar_value == '''+('0' if name == 'p504' else '1')+''' &&
          value.dependencies == NL_DEPENDENCY_FREE);
    nl_checked_destroy(call_owned);
    nl_syntax_tree_destroy(call_tree);
    nl_parser_destroy(call_parser);
    nl_source_destroy(call_source);'''
    current = raw.decode().replace(before, after)
    if name == 'p603':
        current = p603_parser_current(current)
    (output/(name+'_current.c')).write_text(current)
    print('P1117 current oracle preserves original',name,digest)
