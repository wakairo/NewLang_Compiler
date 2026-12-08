# Independent R acceptance for ordinary IF and Return

These fixtures were authored for R issue #2174 against Draft17.47 at
`6d0e2d7fbe4780fad1889c5fc38d2f9204467dea`. The rules are §§13.5a, 16.4, 17.4,
18.5–8, 19.1, 27.2–4 and 27.9. The existing §13.8 loan closes before each
explicit Return. The one-parameter family and `usize` argument use §§21.4a–b.

## Mandatory SOURCE and CHECK

SOURCE parses each file, including the semantic negatives. CHECK accepts
the valid file and checks every definition. The observer supplies an unknown
typed Boolean to each witness call. The `main` definitions provide concrete
selectors in ordinary source. Values below are in declaration order.

| Fixture | Actual normal package | Same edge's outer state and continuation |
| --- | --- | --- |
| `two-normal.nl` | Then yields `Ticket(41,Gauge(19,513))`; else yields `Ticket(53,Gauge(19,513))`. | The then state installs `Gauge(29,701)`; the else state installs `Gauge(31,887)`. Both keep seal 109 and the independent archive payload `Gauge(19,513)`. Report pairs the ticket with that edge's observed field. Whole Ticket and Gauge patterns create fresh exact receivers. |
| `unilateral.nl` | Then receives displaced 16; else reads original 16. | Then makes one Change to rate 67. Else keeps rate 16 with zero Changes. Both preserve trace 91. The received Sample is respectively `(16,67,91)` and `(16,16,91)`. The equal IF result numbers do not determine the state. |
| `unchanged.nl` | Both edges yield 23. | Both fields retain their packages and facts, rate 23 and trace 83. This is a no-Change and same-state precision control. |
| `mixed-return.nl` `return_then` | Else alone yields `Valve(47,92)`. | Else changes to 47, closes its loan, and the fresh receiver supplies the continuation result 47. Then changes to 61, closes its loan, and explicitly Returns scalar 61. |
| `mixed-return.nl` `return_else` | Then alone yields displaced scalar 17. | Then changes to 57, closes its loan, and the continuation constructs `Valve(57,17)`. Else changes to 73, closes its loan, and explicitly Returns `Valve(73,94)`. |
| `all-return.nl` | Zero normal edges. | Then changes and Returns 79; else changes and Returns 88. Each loan closes first. The IF has no normal result, type, unit edge or state join. |
| `nested.nl` | Outer then obtains 38 only through inner else. Outer else contributes 24. | Inner then changes and Returns 68 to the enclosing function; inner else changes to 38 and reaches both normal joins. Outer else keeps 24. The normal alternatives preserve neighbor 96. |
| `older-field.nl` | Previously selected straight-line field control. | Rate 13 is displaced by 71 and forwarded into trace 58. The final rate/trace are 71/13. This shape retains its supported CHECK and C17/native behavior. |

Authenticate the source's actual original, exact nominal and
declaration-indexed child for each Change. Keep the root and fixed child
incarnations. Refresh affected current facts, including the descendants
of a replaced `Gauge<usize>` and the enclosing `Crate` fact. Preserve
disjoint sibling/original packages and current facts. Each receiving binding
has its own place and lifetime. Close all actual loan and lexical scopes.
Each Return follows its actual target, exact result type, output package,
and authorized caller-visible state.

For differing normal alternatives, establish result, post-state,
availability and dependency through the same real edge before widening.
A sound may-set or conservative Unknown can lose exact scalar precision
where §13.5a permits it. It must include the real alternatives and keep
the correlation or conservative obligations needed for safety. Silent CLI
CHECK or matching scalar numbers alone cannot authenticate those links.

## Mandatory refusals

- `nominal-mismatch.nl` has distinct normal result types whose layouts and values match.
- `return-type-mismatch.nl` has a valid normal `u8` arm but Returns a `usize` to the enclosing `u8` function.
- `ending-scope.nl` tries to forward the actual write-loan binders beyond their scopes. The equal reference types do not authorize escape.
- The observer's seeded non-Copy fragment is a public CHECK test. One normal arm consumes the non-Copy binding and the other preserves it. The both-consume control must accept, establishing that consumption is genuinely available in this test.
- Public-validator negatives use copied genuine receipts where available. Validate each intact receipt first. Then test a stale child post-fact, a wrong sibling as owner, an intact receipt from a second actual artifact, a foreign post-state, and a swapped normal-arm role. A failed getter must preserve the previously populated output.
- Failed semantic registration and fragment checking must preserve the public snapshot. A failed fragment cannot issue an artifact. Resource and OOM refusal require rollback too. The pinned public surface has no allocator failure seam in these paths, so that observation remains open.

## Observation and scope

The runner reports CLI CHECK, public SOURCE parsing, public unit registration
and public checked BODY evidence separately. It follows each borrowed IF arm
in its own world and reads actual exact edge packages and available recursive
typed state. The narrow receipts in `if_field.h` are genuine validator
interfaces. A missing expected narrow receipt is an `INTERFACE GAP` and leaves
that control open. Public generic arm/state views do not necessarily expose all
joined alternatives, Return closure checkpoints or fact histories. Claims
requiring absent observations remain open, including allocator fault injection
and any full correlation or issuance proof the public interface cannot exhibit.

The wider caller-reference composition remains a separately scoped witness.
In particular §16.4 does not select by-value product plus an authority-bearing
signature or new ref-base/chained projection. The current corpus checks local
by-value flow and scoped direct-field Change. An applicable existing
scalar-only authorized call would need its genuine caller loan and separate
proof of the postcall state on each exit under §§17.4 and 18.1–8.

C17/native for newly composed cases may refuse before output. That is distinct
from CHECK. This runner observes SOURCE/CHECK and genuine public receipts.
It performs no emitter or native guest run. Initial freeze status is NOT RUN.

## Invocation after separate execution release

Use the authorized compiler, headers and static libraries from the same
build and a dedicated scratch directory. Run on the compiler's native
host target for the associated `size_t` layout facts.

```sh
python3 tests/r-trial8-check-if/run.py \
  --compiler /build/newlangc --include /source/include \
  --libraries /build --scratch /isolated/writable/scratch
```
