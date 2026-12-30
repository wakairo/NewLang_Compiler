<!-- NewLang PR preflight.
     Policy: docs/NewLang_Project_Development_Process.md §4.2
     Procedure: docs/NewLang_Design_Decision_Procedure.md
     Ledger: docs/NewLang_Design_Intent_Ledger.md
     For faithful P/F/tests/docs-only work, state N/A with a reason.
     Independent blind R first-pass must NOT read the design ledger before its disposition. -->

## Track / scope

Track: <!-- M / P / F / R / V / Coordination -->
Issue: <!-- #... -->
Canonical authority: <!-- main SHA or specification tag, fixed spec path / section -->
Change summary and stop condition:

## Historical design audit (§4.2)

<!-- Required for new/changed language semantics, source syntax, API, or promoting a Deferred/Provisional choice. -->
- [ ] I checked [Design Decision Procedure](https://github.com/wakairo/NewLang_Compiler/blob/main/docs/NewLang_Design_Decision_Procedure.md) and the [Design-Intent Ledger](https://github.com/wakairo/NewLang_Compiler/blob/main/docs/NewLang_Design_Intent_Ledger.md), **or** this is a faithful implementation/mechanical change and N/A is justified below.
- [ ] Relevant old proposals/prototypes/old Drafts were compared, **or** searched scope and evidence limitations are stated.
- [ ] The decision is explicit (KEEP / INTENTIONALLY REPLACE / DEFER / N/A) with reasons.
- [ ] Source compatibility and future no-foreclosure risks were assessed, **or** N/A is justified.
- [ ] The Ledger is updated when necessary, **or** the reason no entry is needed is stated.

Historical design audit: <!-- COMPLETED / N/A with reason -->
Ledger IDs / earlier evidence: <!-- DI-... / ledger未登録 + what was searched -->
Decision and rationale: <!-- KEEP / INTENTIONALLY REPLACE / DEFER / N/A -->
Compatibility / no-foreclosure: <!-- what changes, what remains deferred -->
Ledger update: <!-- updated / not needed + reason -->
Known uncertainty: <!-- missing historical source / unknown -->

## Validation / review

For a language capability, record the scope and evidence for each question:

- Running implementation: <!-- CHECK, emission, execution, and relevant edge cases -->
- Use through a function summary: <!-- covered effects, preserved facts, and remaining cases -->
- Use without a body: <!-- the required facts, what can express them today, and how a future checked interface preserves the acceptance floor -->

Tests / CI evidence:
Independent Coordination disposition: <!-- reviewer fills during review; do not self-ACCEPT -->
Known deferred follow-up:
