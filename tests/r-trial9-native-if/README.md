# Track R2178 — Trial 9 independent native IF freeze

**FREEZE / NOT_RUN**, Draft17.47, base `ec18dc28ae091e325b02a24bcb035508ba17b39f`.
Authority: [C FREEZE RELEASE](https://github.com/wakairo/NewLang_Compiler/issues/2178#issuecomment-7551721718).
R author: Track R2178 (AI independent reviewer); Git metadata identifies the actual committing account.
No producer source/test/model/oracle, other-track conclusions or candidate code were consulted.
The only reused test material is the explicitly authorized, immutable R8 suite
at `tests/r-trial8-check-if/` from the base.

## Fixed independent corpus and denominator

`cases.json` holds the complete UTF-8/LF bytes of N01–N46, the
ordered observation arguments, source field paths, independent expected scalar
tuples, and axis labels. Each source is materialized without rewriting.
`manifest.json` freezes every source's byte count and SHA-256, plus the
whole bundle hash. The bundle Git blob is `f08a65a2b826e856a87370d9ef44d71c6f795bbe`.
The source-level predictions are based on Draft §§13.5a, 16.4, 18.5–8,
19.1, 27.2–4, 27.9, scalar arithmetic and the C-released scope, not on P.
Within each row, true/false/true (or all four nested selections) make
repeated calls in one observer process; compare all tuple fields, not just exit 0.
No runtime observation, eligibility verification, harness build or compiler
execution has been made at freeze time.

| R row(s) | Primary independent attack |
|---|---|
| N01–05 | two normal; scalar u8/usize/bool, zero/one/both Change; same result, differing state |
| N06–10 | whole patterns, multiple/same/different children or roots, constructor argument, nested complete product child |
| N11–17 | tail, unit let/discard, scalar discard, direct call, constructor, up to 16 fields, changed identifiers/order/placement |
| N18–23 | all six usize comparisons, before/inside/after loan, distinct receivers |
| N24–28 | bounded usize +,-,*,/,% and the same loan/receiver intersections |
| N29–36 | both mixed Return orientations, distinct normal/Return types, all Return, nested Return and normal continuation |
| N37–40 | by-value formal; updated result, unchanged caller original; normal and Return |
| N41–45 | preselected scalar-ref helper with caller field loan; normal/Return/unit, caller post-state |
| N46 | side-effectful condition (a second evaluation would install 92 instead of 71) |

M01–M07 are the seven prior R8 logical CHECK-positive shapes (one file
has two functions). Their sources are not modified; the native scalar
expectations are recorded separately. OLD is the prior R8 native control.
Candidate C bytes are compared against the exact base for every row whose
base actually emits C; changes require C review. This is not a claim to
have enumerated every earlier P-owned regression.

C disclosed the axes and total 46, not a list of individually identified
producer rows. N01–N46 are an **independent 46-row construction**, not an
assertion of one-to-one correspondence with the producer's 46. The seven
authorized historical rows are kept separately rather than substituted for
or subtracted from the fixed 46. Ask C to reconcile any undisclosed
cross-combination using anonymous IDs only. Do not change either denominator
or original expectations after candidate results. A source-ineligible row
is reported separately, not removed or retroactively declared PASS.

## Execution after a separate C exact-HEAD RELEASE only

Use R-owned execution environment, not P's. No PR or CI workflow is
created by this freeze. No run is dispatched. Respect the three-run cap
for R branch Actions and Process §7 STOP rules. Build provenance is a
required retained input; the script verifies both checkout HEADs and records
binary hashes but cannot independently prove build provenance from a hash alone.
Never inspect producer source or tests to infer expected values.

Materialization, without running the compiler:

    python3 tests/r-trial9-native-if/run.py --out /new/r9-sources --materialize-only

FIRST invocation (illustrative absolute paths, only after C release):

    python3 tests/r-trial9-native-if/run.py --out /new/r9-first \
      --head EXACT_C_RELEASED_SHA \
      --candidate-checkout /candidate --baseline-checkout /base \
      --compiler /candidate-build/newlangc --baseline-compiler /base-build/newlangc \
      --include /candidate/include --libraries /candidate-build \
      --provenance /r/build-provenance.json

The runner preserves unmodified emitted C and strict GCC/Clang native
execution separately from the read-only observation adapter. The adapter
calls actual emitted helper definitions with only the existing Boolean
actuals and observes returned scalar/aggregate fields from a single
activation. It does not construct guest state, synthesize result values,
or use a stable C ABI assumption. It needs an unambiguous symbol/field
mapping from emitted C; automatic exact/unique-token lookup can fail.
A pre-observation mapping may be supplied via `--mapping` as JSON keyed
by row ID with `functions` and `fields` maps from source name/path to
C identifier. Mapping is observation apparatus, not an oracle; document
its derivation solely from emitted C, record it before observing values,
retain any failed FIRST and get C disposition before a second run.
If helper inlining/private lowering prevents direct observation, report
NOT_OBSERVED, never native value PASS from CLI exit 0. No false assumption
that every canonical route is implemented.

Every process has raw stdout/stderr, exit and command metadata. Output
directories must be fresh; no overwrite. Actual semantic/native
discrepancies or unsafe output stop; not-reached rows are NOT_RUN.
A finite positive corpus cannot establish a universal lowering architecture,
source-ownership theorem or Product GO.

## Negative and failure observations

* X1: retained R8 source negatives; exact CHECK exit 3 and named diagnostic;
  C stdout 0; refusal with existing named sentinel.
* X2: run the exact R8 public observer/validator suite, including origin,
  wrong-owner, stale/foreign and retained no-clobber controls. A missing
  interface or failed retained probe is not PASS.
* X3: `fault_public.c` uses R8 public API and GNU ld malloc/calloc/realloc
  wrapping, in independent registration and fragment calls. It checks
  snapshots, no partial artifact, and same-world retry. The bounded sweep
  reports its actual coverage. This is supplemental allocation fault
  evidence, not a claim that the project's specific allocator failpoint
  has been exercised.
* X6/X7: exact project's prepublication failpoint invocation must come
  from C (not guessed by inspecting P). The runner accepts a C-approved
  JSON `--fault-config` with `prepublication_indices`, `hit_stderr_regex`,
  and optional `env`/ `args` using {n} substitution. Only actual
  failure with verified hit and zero stdout is credited. Named refusal
  preserves sentinel bytes, inode, mtime and sibling entries. Semantic
  named-output negatives are independently checked even without the seam.
  The undisclosed project-specific X3/X6/X7 failpoint is NOT_TESTED until
  identified and executed. X5 out of scope does not waive unsafe STOP.

The exact source/expectations, all original R8 Git blob hashes and runner
are frozen before the P HEAD is disclosed to R. Mechanical apparatus
correction is a separately retained revision under Process §7.6, not
permission to rewrite original FIRST or the oracle. No claims of general
coverage, correctness, or native PASS are made at this stage.
