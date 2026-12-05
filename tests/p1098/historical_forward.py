"""Exact prospective private-attachment projection; original P605/P634 run intact."""
from pathlib import Path
import hashlib
import json
import runpy
import shutil
import subprocess
import sys
import tempfile

FIELDS = (b'    struct NLLinearBreakProof *linear_breaks;\n'
          b'    void (*destroy_linear_breaks)(NLCheckedFragment *);\n')
PRECEDING = (b'    struct NLIfFieldProof *if_fields;\n'
             b'    void (*destroy_if_fields)(NLCheckedFragment *);\n')
FOLLOWING = b'    struct NLCopyBodyProof *copy_body;\n'
CAPTURED_INCLUDE = b'#include "captured_trace_internal.h"\n'
CAPTURED_HEADER = b'#define NEWLANG_SEMANTIC_INTERNAL_H\n\n' + CAPTURED_INCLUDE
CAPTURED_FIELD = b'    NLCapturedChange *field_changes[NL_CAPTURED_CHANGE_CAPACITY];\n'
CAPTURED_STORAGE = CAPTURED_FIELD + b'    size_t field_change_count;\n'
# P1393's private temporal event attachment and internal-only declarations.
READ_FIELD = b'    struct NLCapturedReads *captured_reads; /* owned temporal read events */\n'
READ_DECLS = (b'NLCheckStatus nl_captured_read_begin(NLCheckedFragment *, NLCheckedKind,\n'
              b'                                     const NLSemanticContext *);\n'
              b'NLCheckStatus nl_captured_read_end(NLCheckedFragment *, NLCheckedNodeId,\n'
              b'                                   const NLSemanticContext *);\n'
              b'bool nl_node_unit_arm_frame(const NLSemanticContext *,\n'
              b'                            const NLSemanticContext *, NLValueId,\n'
              b'                            const NLCheckedNodeView *);\n')
RETURN_RECEIPT_FIELD = (
    b'    NLQuantityReturnReceipt\n'
    b'        *quantity_return_receipt; /* owned private CHECK issuance record */\n'
)
RETURN_RECEIPT_PRECEDING = (
    b'    NLControlTarget *function_target; /* owned boundary identity, if any */\n'
)
RETURN_RECEIPT_FOLLOWING = b'    const NLSource *source;\n'
RETURN_RECEIPT_PLACEMENT = (
    RETURN_RECEIPT_PRECEDING + RETURN_RECEIPT_FIELD + RETURN_RECEIPT_FOLLOWING
)
ARRAY4_READ_CHECKPOINT = (
    b'    /* Owned checkpoint of the exact read before its temporary results end. */\n'
    b'    NLSemanticContext *array4_read_world;\n'
    b'    NLCheckedNodeId array4_read;\n'
)
ARRAY4_READ_CHECKPOINT_PLACEMENT = (
    b'    NLArray4Capture *array4_more; /* owned source-order event chain */\n'
    + ARRAY4_READ_CHECKPOINT
    + b'    /* Borrowed finite IF fork lineage. Never authority, ownership, or a\n'
)
SCALAR_COPY_ARM_DECL = (
    b'bool nl_scalar_copy_arm_frame(const NLSemanticContext *,\n'
    b'                              const NLSemanticContext *, NLValueId,\n'
    b'                              const NLCheckedNodeView *);\n'
)
SCALAR_COPY_ARM_DECL_PLACEMENT = (
    READ_DECLS + SCALAR_COPY_ARM_DECL
    + b'NLCheckStatus nl_captured_closure_create(const NLSemanticContext *,\n'
)

# Exact nominal additions to the live header, including P2127 target facts.
NOMINAL_HEADER_BLOCKS = {
    'nominal_types': (
        b'} NLRawRegionEntry;\n\n',
        b'typedef struct {\n'
        b'    size_t size, alignment, maximum;\n'
        b'} NLNominalUsizeTarget;\n\n'
        b'/* One source declaration, with one lexical formal. Zero in a field\'s type\n'
        b' * expression refers to that formal. The shared declaration, not its name or\n'
        b' * location, identifies the family across ordinary context clones. */\n'
        b'typedef struct {\n'
        b'    size_t owners;\n'
        b'    char *name, *formal;\n'
        b'    NLAggregateField fields[NL_SEMANTIC_MAX_FIELDS];\n'
        b'    size_t field_count;\n'
        b'    size_t function;\n'
        b'    const NLSyntaxView *producer; /* borrowed from the retained main body */\n'
        b'    NLNominalUsizeTarget usize_target;\n'
        b'} NLNominalFamily;\n\n'
        b'typedef struct {\n'
        b'    size_t size, alignment;\n'
        b'    size_t field_offsets[NL_SEMANTIC_MAX_FIELDS];\n'
        b'} NLNominalLayout;\n\n',
        b'typedef struct {\n    char *name;\n',
    ),
    'nominal_type_fields': (
        b'typedef struct {\n    char *name;\n',
        b'    const NLNominalFamily *nominal_family; /* borrowed from owning context */\n'
        b'    NLTypeId nominal_argument;\n',
        b'    bool incomplete, recursive_header;\n',
    ),
    'nominal_context_field': (
        b'    size_t region_count, raw_interval_count;\n',
        b'    NLNominalFamily *nominal_family;\n',
        b'};\n',
    ),
    'nominal_declarations': (
        b'NLCheckStatus nl_sem_fresh_fact(NLSemanticContext *, NLValueFactId *);\n',
        b'NLNominalUsizeTarget nl_native_usize_target(void);\n'
        b'bool nl_nominal_prepare_usize_target(const NLSemanticContext *,\n'
        b'                                     NLNominalUsizeTarget *);\n'
        b'const NLNominalUsizeTarget *nl_nominal_usize_target(const NLSemanticContext *);\n'
        b'NLTypeId nl_nominal_lookup(const NLSemanticContext *, NLTypeId);\n'
        b'NLCheckStatus nl_nominal_instantiate(NLSemanticContext *, NLTypeId, NLTypeId *);\n'
        b'bool nl_nominal_instance(const NLSemanticContext *, NLTypeId);\n'
        b'bool nl_nominal_layout(const NLSemanticContext *, const NLTypeId *, size_t,\n'
        b'                       NLNominalLayout *);\n',
        b'bool nl_fixed_type(const NLSemanticContext *, NLTypeId);\n',
    ),
}

# The adopted arithmetic file was byte-identical from P605 through this base.
# Keep its real Git blob in the test tree for offline/shallow CI. It is used only
# by the old checksum fixture, never compiled or substituted into live sources.
ADDITION_BASE = 'f7c277af59a4c4281c07fd6d3cc1d98f8bf88f48'
ADDITION_BLOB = '901f758a9f1b937cdb854c86be42bdaedd32cdad'

def blob_id(data):
    return hashlib.sha1(b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest()

def historical_addition(repo, frozen):
    path = 'src/usize_addition.c'
    historical = (repo / 'tests/p1492/history/usize_addition-p605.c').read_bytes()
    assert blob_id(historical) == ADDITION_BLOB
    assert hashlib.sha256(historical).hexdigest() == frozen[path]
    current = (repo / path).read_bytes()
    current_blob = subprocess.check_output(
        ['git', '-C', str(repo), 'rev-parse', 'HEAD:' + path], text=True).strip()
    assert blob_id(current) == current_blob, 'current arithmetic differs from frozen Git HEAD'
    print(json.dumps(dict(historical_path=path, base_commit=ADDITION_BASE,
                          historical_git_blob=ADDITION_BLOB,
                          historical_sha256=frozen[path], current_git_blob=current_blob,
                          current_sha256=hashlib.sha256(current).hexdigest(),
                          current_compiler='unchanged; original P605 public/native checks run')),
          flush=True)
    return historical

def project(data):
    for before, block, after in NOMINAL_HEADER_BLOCKS.values():
        assert data.count(block) == data.count(before + block + after) == 1
        data = data.replace(block, b'', 1)
    # P2045 added two private blocks to the live header. Remove each exact
    # block at its original location for the historical checksum fixture.
    assert data.count(ARRAY4_READ_CHECKPOINT) == data.count(ARRAY4_READ_CHECKPOINT_PLACEMENT) == 1
    assert data.count(SCALAR_COPY_ARM_DECL) == data.count(SCALAR_COPY_ARM_DECL_PLACEMENT) == 1
    data = data.replace(ARRAY4_READ_CHECKPOINT, b'', 1).replace(SCALAR_COPY_ARM_DECL, b'', 1)
    # P1643 adds one private attachment to NLCheckedFragment. Admit it only
    # between the original function target and source, for this checksum view.
    assert data.count(RETURN_RECEIPT_FIELD) == data.count(RETURN_RECEIPT_PLACEMENT) == 1
    data = data.replace(RETURN_RECEIPT_FIELD, b'', 1)
    # P1387 changes only private storage spelling here. This projection is
    # confined to old checksum fixtures, never CHECK or the live compiler.
    # Keep their original full-header digest and every old corruption gate.
    assert data.count(READ_FIELD) == data.count(READ_DECLS) == 1
    assert data.count(b'    void (*destroy_field_changes)(NLCheckedFragment *);\n' + READ_FIELD) == 1
    data = data.replace(READ_FIELD, b'', 1).replace(READ_DECLS, b'', 1)
    assert data.count(CAPTURED_INCLUDE) == data.count(CAPTURED_HEADER) == 1
    assert data.count(CAPTURED_FIELD) == data.count(CAPTURED_STORAGE) == 1
    data = data.replace(CAPTURED_HEADER, CAPTURED_HEADER.replace(CAPTURED_INCLUDE, b''), 1)
    data = data.replace(CAPTURED_FIELD, b'    NLCapturedChange *field_changes[6];\n', 1)
    assert data.count(FIELDS) == 1
    assert data.count(PRECEDING + FIELDS + FOLLOWING) == 1
    return data.replace(PRECEDING + FIELDS + FOLLOWING, PRECEDING + FOLLOWING, 1)

def main():
    mode, *args = sys.argv[1:]
    repo = Path(__file__).resolve().parents[2]
    header = (repo / 'src/semantic_internal.h').read_bytes()
    projected = project(header)
    # Preserve the new attachment's own safety gate as well as all original
    # older-field corruption counterexamples run by P634.
    malformed = {
        'missing': header.replace(FIELDS, b'', 1),
        'duplicate': header + FIELDS,
        'misplaced': header.replace(FIELDS, b'', 1) + FIELDS,
        'wrong_type': header.replace(b'NLLinearBreakProof *linear_breaks', b'NLForeignProof *linear_breaks', 1),
        'wrong_destructor': header.replace(b'destroy_linear_breaks)', b'destroy_foreign)', 1),
        'missing_read_attachment': header.replace(READ_FIELD, b'', 1),
        'duplicate_read_attachment': header + READ_FIELD,
        'misplaced_read_attachment': header.replace(READ_FIELD, b'', 1) + READ_FIELD,
        'missing_read_declarations': header.replace(READ_DECLS, b'', 1),
        'duplicate_read_declarations': header + READ_DECLS,
        'missing_capture_include': header.replace(CAPTURED_INCLUDE, b'', 1),
        'duplicate_capture_include': header + CAPTURED_INCLUDE,
        'misplaced_capture_include': header.replace(CAPTURED_INCLUDE, b'', 1) + CAPTURED_INCLUDE,
        'missing_capture_storage': header.replace(CAPTURED_FIELD, b'', 1),
        'duplicate_capture_storage': header + CAPTURED_FIELD,
        'misplaced_capture_storage': header.replace(CAPTURED_FIELD, b'', 1) + CAPTURED_FIELD,
        'wrong_capture_capacity': header.replace(CAPTURED_FIELD, CAPTURED_FIELD.replace(b'NL_CAPTURED_CHANGE_CAPACITY', b'8'), 1),
        'missing_return_receipt': header.replace(RETURN_RECEIPT_FIELD, b'', 1),
        'duplicate_return_receipt': header + RETURN_RECEIPT_FIELD,
        'misplaced_return_receipt': header.replace(
            RETURN_RECEIPT_PLACEMENT,
            RETURN_RECEIPT_PRECEDING + RETURN_RECEIPT_FOLLOWING + RETURN_RECEIPT_FIELD, 1),
        'wrong_return_receipt_spelling': header.replace(
            RETURN_RECEIPT_FIELD,
            RETURN_RECEIPT_FIELD.replace(b'quantity_return_receipt', b'quantity_return_proof'), 1),
        'wrong_return_receipt_type': header.replace(
            RETURN_RECEIPT_FIELD,
            RETURN_RECEIPT_FIELD.replace(b'NLQuantityReturnReceipt', b'NLForeignReturnReceipt'), 1),
        'missing_array4_read_checkpoint': header.replace(ARRAY4_READ_CHECKPOINT, b'', 1),
        'duplicate_array4_read_checkpoint': header + ARRAY4_READ_CHECKPOINT,
        'misplaced_array4_read_checkpoint': header.replace(
            ARRAY4_READ_CHECKPOINT, b'', 1) + ARRAY4_READ_CHECKPOINT,
        'wrong_array4_read_checkpoint_type': header.replace(
            ARRAY4_READ_CHECKPOINT,
            ARRAY4_READ_CHECKPOINT.replace(b'NLCheckedNodeId', b'NLValueId'), 1),
        'missing_scalar_copy_arm_declaration': header.replace(SCALAR_COPY_ARM_DECL, b'', 1),
        'duplicate_scalar_copy_arm_declaration': header + SCALAR_COPY_ARM_DECL,
        'misplaced_scalar_copy_arm_declaration': header.replace(
            SCALAR_COPY_ARM_DECL, b'', 1) + SCALAR_COPY_ARM_DECL,
        'wrong_scalar_copy_arm_declaration': header.replace(
            SCALAR_COPY_ARM_DECL,
            SCALAR_COPY_ARM_DECL.replace(b'NLValueId', b'NLCheckedNodeId'), 1),
    }
    for label, (_, block, _) in NOMINAL_HEADER_BLOCKS.items():
        missing = header.replace(block, b'', 1)
        malformed[f'missing_{label}'] = missing
        malformed[f'duplicate_{label}'] = header + block
        malformed[f'misplaced_{label}'] = missing + block
        malformed[f'wrong_{label}'] = header.replace(
            block, block.replace(b'NLNominal', b'NLWrongNominal', 1), 1)
    for label, bad in malformed.items():
        try:
            project(bad)
        except AssertionError:
            print('P1098 new private attachment counterexample rejected', label)
        else:
            raise AssertionError('accepted malformed private attachment: ' + label)
    with tempfile.TemporaryDirectory(prefix='p1098-historical-') as temp:
        work = Path(temp)
        files = json.loads((repo / 'tests/p605/frozen.json').read_bytes())['adopted_proof_files']
        old_addition = historical_addition(repo, files)
        for name in files:
            target = work / name
            target.parent.mkdir(parents=True, exist_ok=True)
            if name == 'src/semantic_internal.h':
                data = projected
            elif name == 'src/usize_addition.c':
                data = old_addition
            else:
                data = (repo / name).read_bytes()
            target.write_bytes(data)
        for name in ('p605', 'p603'):
            shutil.copytree(repo / 'tests' / name, work / 'tests' / name, dirs_exist_ok=True)
        print('P1098 exact historical Git-blob/header fixture; old scripts/oracle and live compiler unchanged', flush=True)
        if mode == 'p634':
            assert len(args) == 1 and Path(args[0]).resolve() == repo.resolve()
            sys.argv = [str(repo / 'tests/p634/hash_gate_test.py'), str(work)]
            runpy.run_path(str(repo / 'tests/p634/hash_gate_test.py'), run_name='__main__')
        elif mode == 'p605':
            assert len(args) == 5
            args[3] = str(work / 'tests/p605')
            sys.argv = [str(repo / 'tests/p605/integration_test.py'), *args]
            runpy.run_path(str(repo / 'tests/p605/integration_test.py'), run_name='__main__')
        else:
            raise SystemExit('expected p634 or p605')

if __name__ == '__main__':
    main()
