# NewLang v0 仕様の変更履歴

Pank V-1.0 の整理裁定と旧経路・固定例の対応は [DI-042](../NewLang_Design_Intent_Ledger.md#di-042--pank-v-10-の凍結に向けた経路整理と完成分母) を参照する。

## Pank Minus 0.7（Issue #2334）

保護された `main` の [CURRENT_SPEC](CURRENT_SPEC.md) がこの版を選択した時点で規範となる。比較元の凍結版は [Pank Minus 0.8](https://github.com/wakairo/NewLang_Compiler/tree/spec-minus-0.8)。

- §§5.6、6、21.8。 `true`／`false`、core 整数型、`byte` の意味を、周囲の宣言に依存しないよう確定した。普通の字句 namespace への導入制限は §21.8 に集約し、field／variant label は実型で解決する。
- §§7.4、8.4、27.4。[旧短絡裁定](https://github.com/wakairo/NewLang_Compiler/issues/2265#issuecomment-7720305576) を本文へ統合し、項の範囲、通常直接呼出しの評価、全項の静的検査と到達辺の前提を明記した。assert 述語の追加制約を維持する。
- §§18.1、25.2b、25.9、34.6。固定 Array を完結した具体的な Copy 要素型と固定長に基づく通常の値とし、公開構築、local、全体 Copy、普通の値引数／結果、実貸出からの span の範囲を定めた。

[設計判断 DI-045–047](../NewLang_Design_Intent_Ledger.md#di-045) · [設計レビュー #2335](https://github.com/wakairo/NewLang_Compiler/pull/2335)

---

固定パスへ移行する直前の Draft 17.49 に含まれていた前付けを、当時の表記のまま収録します。
現行の規範は [v0 仕様書](NewLang_v0_spec.md) で確認できます。
旧版と行参照は [Draft 17.49 の元ファイル](NewLang_v0_spec_Draft17_49.md) で参照できます。

---

# NewLang v0 仕様書（Draft 17.49）

> **PROPOSED (unmerged).** Draft17.49 directly inherits selected Draft17.48. This candidate takes effect only after independent review and protected-main adoption with explicit CURRENT_SPEC selection of Draft17.49.
>
> この文書は、NewLang v0 コンパイラを実装し、設計をスクラップ・アンド・ビルドするための仕様書である。
> ISO 規格相当の網羅性・厳密性・用語整備を目標としない。
>
> v0 で最も重要なのは、**実装可能な意味論の核を明示し、設計上の仮定を検証可能にすること**である。
> 表面構文は、意味論が確定している場合でも暫定でよい。



## Draft 17.49 の主変更（Issue #2198 — bounded non-Copy IF and Return）

On protected-main selection of Draft17.49, §18.1e adds a bounded ordinary non-Copy IF and function exit source profile for original OneBacking grants of the selected two-site H allocator, with a same-original LiveTail IF control. Eligibility follows edge-specific placement, original authority and exit responsibilities. See DI-034.

## Draft 17.48 の主変更（Issue #2190 — bounded non-Copy whole-value transport）

Upon reviewed protected-main CURRENT_SPEC selection of Draft17.48, §18.1d clarifies the normal-completion variants of the selected LiveTail producer and extends the selected two-H source unit by narrowly bounded ordinary whole-value transport of the existing LiveTail and OneBacking packages. It selects one/two lexical rebinds or one/two direct calls of one transparent non-generic relay at the stated positions, and confirms the same-packet two-terminal-arm Copy policy MATCH. The carrier-independent consume-out, destination, dependency and normal-exit rules remain those of §§4.7, 13.5a–c, 14.5, 16.1, 18.2–8, 19, 26 and 27. The independent original heap root and its authority relations are not moved by a package transfer. No new carrier, issuer, owner model, allocation operation, general forwarding API or failure protocol is selected; §16.4 remains Copy-only. See DI-033.

These source witnesses and refusals are predictions, not new implementation or proof results. The Trial 11 matrix and its denominator are frozen separately by Coordination after Gate E; the selected earlier sources and their historical evidence remain available. Product GO #624 PAUSED / H1 and #2116 HOLD.

## Draft 17.47 の主変更（Issue #2154 — ordinary by-value Copy nominal products）

Upon reviewed protected-main selection of Draft17.47, §16.4 admits ordinary declarations and by-value operations for finite, completed Sized and structurally Copy nominal products. It includes eligible concrete instances of the existing source-selected family in the specified ordinary positions. The earlier closed ordinary width/count and applied-type use-context fences give way only in this category. The existing field identity, Copy, scope, by-value call, target layout and authority rules carry forward. The earlier exact profiles and revision histories below retain their scope. See DI-032.

The source examples and refusals are predictions. Compiler SOURCE/CHECK/owned/C17/native for this source amendment are **NOT_RUN** in this decision.

## Draft 17.46 の主変更（Issue #2124 — one additional concrete Sized argument）

Upon reviewed protected-main CURRENT_SPEC selection of Draft17.46, §21.4b extends only the bounded nominal-family source envelope of §21.4a to the resolved core argument `usize` with a direct explicit, representable `usize(n)` literal in the dependent field. The existing one/two-original, one whole-pattern, same-scope typed Copy contract and the selected `u8`/`byte` cases, including the named octet producer, carry forward. The same family substitution, identity, property and layout model applies. Concrete layout must use sound target-associated size and alignment facts; the selected C17 implementation must bind and check its actual `size_t` facts, not assume a host layout. No general layout query, ABI, additional producer/consumer, associated registration or authority is selected. See DI-031.

The source witnesses and refusals below are predictions. SOURCE/CHECK/owned/C17/native for the new route and its target-fact refinement require separately authorized implementation and independent evidence. Product GO #624 PAUSED / H1 HOLD.

## Draft 17.45 の主変更（Issue #2117 — first type-driven nominal generic source）

Upon reviewed protected-main CURRENT_SPEC selection of Draft17.45, §21.4a adds one bounded ordinary source route for a nonrecursive nominal family with a Sized formal type parameter, explicit concrete type application, complete named construction, exact whole-value destructuring and an ordinary typed local Copy. The family, resolved argument, substituted field types, nominal identity, derived properties and target layout are a common type-driven model, not separate fixtures for the two first arguments. A named `u8` to `byte` producer before construction supplies a real `byte` value. The existing declaration, construction, lookup and value-use rules are preserved outside the stated exception. No dependent associated registration, generic function body, additional ownership rule or ABI is selected. See DI-030 for the historical comparison.

The source witnesses and refusals are predictions. The selected Draft17.44 profiles and all earlier revision histories carry forward. SOURCE/CHECK/owned/C17/native conformance requires separately authorized implementation and independent evidence. Product GO #624 PAUSED / H1 HOLD.

## Draft 17.44 の主変更（Issue #2056 — one local Some-arm destination update）

Upon explicit selection of Draft17.44 by reviewed protected main, §17.32.7 adds one closed ordinary source alternative to the selected Draft17.43 rules. One separately live ordinary two-`u8` nominal destination can coexist with one selected direct Array original. One existing direct-field write loan and one ordinary `replace` may occur only in the actual Some arm of its single same-scope Copy read and exhaustive scalar match. The None arm takes no destination loan and performs zero Changes. The selected Array construction, access and current-state rules and the ordinary field, loan, dependency and join rules carry forward.

The change is limited to local source eligibility. The witness and refusal are predictions. Compiler SOURCE/CHECK/owned/C17/native and independent verification of this composition require separate release and evidence. Product GO #624 PAUSED / H1 HOLD. The revision notes below retain their original selection history.

## Draft 17.43 の主変更（Issue #2051 — one present literal in a selected fixed Array）

When reviewed protected main selects Draft17.43 through CURRENT_SPEC, §17.32.6 adds one bounded initializer alternative to the selected Draft17.42 source. It admits zero or one immediate qualified Some with an explicit u8 decimal literal in each already eligible four-position Array constructor. The already selected §17.32.5 read can then observe the current Some or None of the actual child in the same lexical loan. All other selected Draft17.42 rules carry forward. The revision notes below retain their original selection history.

## Draft 17.42 の主変更（Issue #2036 — bounded Array4 typed read SOURCE candidate）

本revisionは選択済みDraft17.40を直接継承し、別提案Draft17.41/PR #1893を含めない。独立reviewを経たprotected mainのCURRENT_SPECが本Draftを選択した場合にのみ、§17.32.5の限定sourceを選択する。それまではPROPOSED (unmerged)。既存の直接4×None Array構築と全core semanticsは維持する。新しいsourceは既存の元Arrayへのlexical read loan、§25.2のtyped element projection、現在のOption値のCopy readと同scope内の直接利用に限る。compiler実装/真正owned/C17/native・Product GOを示さない。

## Draft 17.39 の主変更（Issue #1840 — 限定SOURCE候補）

The proposed source addition is [§3.2b.8](https://github.com/wakairo/NewLang_Compiler/blob/68e541f70ba39a0ef09000a675d9b9f2f0b444ee/docs/reference/NewLang_v0_spec_Draft17_49.md#32b8-one-cached-tail-read-while-detached-original-c-remains-live). If Draft17.39 is reviewed and selected by protected `main` CURRENT_SPEC, the previously selected Draft17.38 rules carry forward unchanged. The revision notes below retain their original selection history.

## Draft 17.38 の主変更（C832 / Issue #1407 — CURRENT_SPEC選択時の限定SOURCE採用）

**Authority and adoption fence:** Anchored adopted Compiler/main `6e351e76ee8ef03cb77717375431462166e3b21a` / `CURRENT_SPEC`→Draft17.37. [M1405 Gates A–C / C827 FINAL](https://github.com/wakairo/NewLang_Compiler/issues/1405#issuecomment-6854203411) and [Coordination C831 docs-candidate release](https://github.com/wakairo/NewLang_Compiler/issues/1405#issuecomment-6868259551) authorize exactly a *candidate* contextual source spelling, **not** a new memory law or an adopted compiler facility. This Draft is normative **only if** independently reviewed and selected by protected `main` `CURRENT_SPEC`; an unmerged PR branch's own selector is not adoption.

**The one source-eligibility addition:** [§8.2](https://github.com/wakairo/NewLang_Compiler/blob/68e541f70ba39a0ef09000a675d9b9f2f0b444ee/docs/reference/NewLang_v0_spec_Draft17_49.md#82-unchecked), [§10.1](https://github.com/wakairo/NewLang_Compiler/blob/68e541f70ba39a0ef09000a675d9b9f2f0b444ee/docs/reference/NewLang_v0_spec_Draft17_49.md#101-ptr---ref) and [§21.8](https://github.com/wakairo/NewLang_Compiler/blob/68e541f70ba39a0ef09000a675d9b9f2f0b444ee/docs/reference/NewLang_v0_spec_Draft17_49.md#218-ordinary--future-qualified-lookup) clarify a single operation-local explicit H read-ref form:

~~~newlang
unchecked ref_from_ptr(read, p, stable)
~~~

Here `p` and `stable` are actual existing appropriately typed bindings from an **already selected** bounded H source profile, and `stable` is a live `ref<read,LifetimeDomain>` to the real current target-governing Domain. `unchecked` is a **contextual prefix** for this exact core source expression, not a new globally reserved word: ordinary `fn unchecked(...)`, `let unchecked = ...` and `unchecked(x)` keep their preexisting ordinary lookup/binding semantics wherever otherwise admissible. The older conceptual `unchecked ref_from_ptr(p,stable)` in §10.1 is not a second two-operand actual H source form.

**Only the already selected semantic obligation is used:** §8.2's one **actually true, not proven** human/author precondition may be explicitly assumed at this operation; if false it is UB in Debug and Release. The source operation cannot mint a root/Allocation/Backing/Storage/Domain, omit `stable` or its live loan, upgrade read→write, escape ref scope, erase Change/Reset/branch-state obligations, or manufacture checked provenance/owner proof. A downstream certified artifact must keep the distinction between *human-assumed* and *compiler-proved* facts; selection of this Draft/source rule does not prove Production can implement that representation. §20.4 keeps ordinary-safe caller free from hidden human proof.

**Explicit non-adoptions:** NO operation-local `unchecked` on arbitrary calls, no `unchecked ref_from_ptr(write,...)`, unchecked block, ambient function permission, general `requires fn` source, generic graph/owner/issuer, ABI/FFI, public safe wrapper, or new H5 append Change law. [M1401's earlier, unmerged *text-only* Draft17.38 §3.2b.8 / DI-022 append](https://github.com/wakairo/NewLang_Compiler/issues/1401#issuecomment-6852306779) is **NOT** copied into this Draft. Ledger's different history is indexed at **DI-023**, selected only when reviewed protected main `CURRENT_SPEC` names Draft17.38; before that selection it remains **PROPOSED / UNMERGED**. The complete Draft17.37 selected old6 / exact9 / postfree read-only source and all other inherited rules remain unchanged.

---

## Draft 17.37 の主変更（CURRENT_SPEC選択時の限定source採用）— Issue #1390 C774 / Coordination C785

**Authority and decision state:** [M #1390 frozen independent historical Gates A–C INITIAL](https://github.com/wakairo/NewLang_Compiler/issues/1390#issuecomment-6845196319) was posted and read back before this documentation proposal. Its fixed approved source is protected Compiler/main `feb8398e136949b765fcfd3abf086f9ccbf145d8` (tree `5cc5428eec6e92d54a081e86e3dae7049bd7a6da`) and `CURRENT_SPEC`→normative **Draft17.36**. [Coordination C785 independent Gate E ACCEPT](https://github.com/wakairo/NewLang_Compiler/pull/1394#pullrequestreview-5887475888) reviews exactly this bounded source-only delta. **Draft17.37 becomes normative only after reviewed merge into main with `CURRENT_SPEC` explicitly selecting this Draft**; previous branches using Draft17.36 do not admit the postfree continuation. PR publication or candidate-only CI alone never constitutes selection; source-law selection does not imply compiler SOURCE/CHECK/owned/C17/native support. Draft17.36's complete old6/exact9 source rules are retained unchanged.

**One bounded source-only alternative when CURRENT_SPEC selects this Draft:** §3.2b.7 selects one continuation of the **already selected exact9** five-H original graph. After the three authentic all-live last-C unlink Changes, finish the **same original C** through `destroy→erase_slot/full raw→finalize_domain→deallocate` using its true `ptr_C/Allocation_C/D_C` while preserving still-live src/A/B/dst. Next, **read the real current `A.prev`** through a genuine live A read ref under `D_A`, consuming/copying the current `Option<ptr<Node>>` value, then in a complete `Some(cached_tail_ptr)` match reborrow **the genuine still-live B original** using B's own `D_B` and that *actual matched ptr* to read the current `B.next` link. The None arm is exhaustive and never reborrows B. Finally free **the other four** existing originals once each, preserving total five exact releases, all original five static fallible sites and all 0–5 failure worlds. This is **not** an extra allocation or a general traversal/owner/graph/lifetime law. The current `A.prev=Some(B)` source fact is derived from original exact9 Change #8 and must not be replaced with direct known `ptr_B`/host observer values.

**Non-goals and value:** Do not admit append, new owner/refund/adopter, generic pointer dereference, separate H5 payload read, general Option graph traversal, new public issuer, automatic membership verification, callback, FFI/ABI, module-safe facade, or an atomic transaction. Saving an old copied `Some(C)` before unlink and trying to safely reborrow C **after** its actual EndRoot must be rejected, whereas an inert copy of its pointer may remain without granting liveness. A still-live cached nonmember is a library-policy error, not automatically UB. This proposal gets closer to real use-after-free falsification but does not implement historical cJSON delete→append or demonstrate author+ordinary-safe-caller audit locality advantage over well-factored C. Product GO #624 PAUSED, H1 #268 HOLD.

---


## Draft 17.36 の主変更（CURRENT_SPEC選択時の限定source採用）— Issue #1383 C748

**Authority / selected only upon CURRENT_SPEC selection:**
[M #1383 Gate A–C INITIAL](https://github.com/wakairo/NewLang_Compiler/issues/1383#issuecomment-6840924461)
precedes the original source-only candidate. Historical proposal base main
`bf4abd3e1b5a2eb4cfe9eb5eee194d893e58762d` selected Draft17.35; the candidate was independently
reviewed by [F #1384 F1 FINAL](https://github.com/wakairo/NewLang_Compiler/issues/1384#issuecomment-6841628672),
with its disclosed scenario-level prior exposure and one raw-Storage wording correction by C,
then **[Coordination C760 Gate E](https://github.com/wakairo/NewLang_Compiler/pull/1385#pullrequestreview-5885095370) ACCEPTED the exact bounded source-only delta**.
This Draft17.36 is normative **only for an adopted branch whose CURRENT_SPEC explicitly selects it**;
unmerged PRs and candidate CI alone never establish canonical main adoption. Previous Draft17.35
source/semantic choices are inherited unchanged; historical version-specific status notes remain
historical and do not withdraw inherited selected rules. New nine-Change Production source/CHECK/owned/C17/native
remain a future implementation/verification task, not a consequence of selecting the Draft.

**Exactly one additive source-selection difference:**
[§3.2b.6 below](https://github.com/wakairo/NewLang_Compiler/blob/68e541f70ba39a0ef09000a675d9b9f2f0b444ee/docs/reference/NewLang_v0_spec_Draft17_49.md#32b6-draft-1736-c748--exact-all-live-last-c-unlink-by-three-further-changes)
selects one alternative all-five-success continuation when CURRENT_SPEC points here to the existing Draft17.30 §3.2b.3 *five
original heap H / three fixed link* closed witness. After the six already selected pre-detach Changes, **all five original typed H roots and their
BackingRegions remain live, with original Allocation and LifetimeDomain authorities available; full raw
Storage claims are recovered only through the existing destroy/erase_slot teardown**. Source then
performs exactly three more **independently scoped** ordinary link `replace` operations, in order: `B.next Some(C)→None` ,
`A.prev Some(C)→Some(B)` , and `C.prev Some(B)→None` . No early root end, owner transfer, extra
allocation, new issuer, new link field, function/loop, general graph/membership rule or ABI is selected.
All original failure arms and exact five-owner teardown remain unchanged. The original six-Change profile
**remains admitted** as a separate choice. Exactly seven or eight arbitrary writes, changed order, or
general post-setup mutations are not authorized.

**Why this variant instead of the earlier candidate:**
[M #1381](https://github.com/wakairo/NewLang_Compiler/issues/1381#issuecomment-6840372512) found a single
seventh Change core-feasible, but
[C747](https://github.com/wakairo/NewLang_Compiler/issues/1381#issuecomment-6840489135) deferred its
value: writing the same tail again is a no-op at the policy level, and setting `A.prev=B` alone while
`B.next=C` violates the list invariant. These **three** writes instead produce a correctly cached
two-member `[A,B]` list and separately live unlinked original C. This is an **application-policy oracle**,
**not** a NewLang authority/membership theorem or a claim that full cJSON Delete→append is implemented.

**Prior provenance and no-foreclosure:** KEEP historical DI-009–014, adopted Draft17.35 DI-019 two-H
scalar read, and all core §§3.1–3.4,10–14,16–18,26–27. M393's five-H fourth-field `@payload` read remains
on [Coordination HOLD](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138373666) ;
the proposed three writes use only already selected pointer fields `@next` /`@prev`. No broad `LiveTail`
owner/adopter, implicit deallocation, generic ptr dereference or public safe API is inferred. The
implementation's six-captured-Change limit is a **trust-boundary cost to investigate**, not permission to
invent an issuer or remove fail-closed checks. Goal remains Value Strategy §1.1: reduce real
library-author + ordinary-safe caller human UB-prevention audit/re-audit dependency closure against
well-factored C. This benefit is **UNMEASURED**; Product GO #624 PAUSED and H1 #268 HOLD.

---

## Draft 17.35 の主変更 — Issue #1267 C332（CURRENT_SPEC選択時の限定source採用）

**Authority / selected status:** [Coordination C340 §4.2 Gate E](https://github.com/wakairo/NewLang_Compiler/pull/1270#issuecomment-6731727909) independently accepted this **source-admission-only** bounded rule. It is **normative solely on branches whose CURRENT_SPEC explicitly selects Draft17.35**; earlier Draft17.34 branches continue rejecting the same H scalar payload source. Gate E does **not** establish actual Production parser/CHECK/owned/C17/native, independent F/R soundness, or Product GO, nor does it itself authorize a new P implementation.

Draft17.34 §16.3.8's **exactly one completed one-link recursive H + one separate ordinary two-u8 T in one semantic unit**, with two same-H fallible original allocation sites, remains the sole eligible source-unit category. Within this category alone, §17.1 below selects **one additional read-only source form** only when CURRENT_SPEC selects Draft17.35 for the already genuine, live, correctly Domain-scoped ordinary `ref<read,H>` root: `read(r@declared_payload_field):u8`. H's second declared u8 scalar field is determined by true nominal/declaration index, not by its spelling. The existing typed projection/Copy/currentness/loan/owner rules are preserved. No new original, Allocation, Domain, Storage, field lifetime, read→write, general ptr dereference, extra H root, cross-root proof or ABI is created.

Draft17.25's link-only `r@link` and explicit payload rejection remain historical for their older bounded source profiles; the new §17.35 source rule, **when CURRENT_SPEC selects Draft17.35**, is their one tightly scoped later exception, **not** an amendment to the old five-root/three-link profile. Earlier [M393 design candidate](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138319527) was not normative; [C393 five-root investment HOLD](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138373666) is preserved. [P1263 SOURCE-LAW STOP](https://github.com/wakairo/NewLang_Compiler/issues/1263#issuecomment-6730741184) remains NOT_RUN at every compiler/native layer. Historical ledger DI-019 is ADOPTED / BOUNDED only when CURRENT_SPEC selects Draft17.35; DI-001/006/007/009/010/014/017/018 and all core laws are KEPT. Product GO #624 PAUSED, H1 #268 HOLD.

## Draft 17.34 の主変更 — Issue #749: single-unit exactly one recursive H + one two-u8 Copy T（**ADOPTED / BOUNDED WHEN CURRENT_SPEC SELECTS**）

**Authority / status:** 本Draft17.34は、Compiler実装固定base `02884b759c86272c0f97c6ab74d3230c49ae5e27`と旧Roadmap-only main `9f14e83026d5790f247a347d8a6b7295b4fa431f`（当時のCURRENT_SPEC→Draft17.33）からの**限定source-only拡張**である。[M #747](https://github.com/wakairo/NewLang_Compiler/issues/747#issuecomment-6353754862)と[M #749候補](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354014024)を経て、[Coordination §4.2 Gate E](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354167119)で既存Draft・Ledgerとの独立照合をACCEPTした。**このDraftがnormativeとなるのは、該当mainのCURRENT_SPECがDraft17.34を選択したときだけ**であり、候補PRやCIのみでは切り替わらない。Draft17.33のcoreと既選定sourceの全内容はそのまま継承する。混合H+Tのparser／semantic／issued-owned／C17/nativeは本source選定時点では未実装・未検証である。

**ただ一つのsource admission差分:** §16.3.8で、選定済みの**一つのcompleted one-link recursive H declaration**（§16.3、§3.2の同一Hに対する二つのfallible allocation site／§18.1a–bの限定owner producer/terminal receiver）と、Draft17.33 §17.1の**一つのcomplete nonrecursive exact-two-u8 Copy+Discardable nominal T declaration**を、**同じ単一semantic unit、同じphysical source input**で宣言し、それぞれの*既存の*bounded known-direct function/source operationを利用することだけを明示的に追加する。H/Tの宣言順序はどちらも許し、§18.1の既存function宣言・definition-time checkingを維持したうえで、両structの間のordinary `fn` placementも**この混合profile限りの新しいsource順序選択**と明記する。一般`compilation_unit := item*`や他のnominal/source categoryを選定しない。既存の五root／三link H専用main profileはこの追加経路の対象外であり、当該profileの従来制約を変更しない。

**法則は変更しない:** Hの二つの**実original allocations**は同じ一つのH nominalの別incarnation／別backing／Allocation／Domainである。Tの二つのlexical originalsは同じ一つのT nominalの独立root／field childである。Tのcurrent ValueFact、旧Copy返値、scoped nonescaping ordinary `ref<write,u8>`／Change／callerへのstate propagationと、HのnonCopy `LiveTail` local→RETURN→callerでの同じR/A/D責任保存は§3/10–14/16–18/20/24/26–27をそのまま適用する。**合成によって権限・provenance・currentness factを発行しない。** 別nominalで型が一致しないところはstructureや数値IDの一致で代用できない。

**STOP・no-foreclosure:** 一般multi-nominal、多H／多T宣言、同一unit外とのsource結合、recursive H増設、多link Hへ任意helperを足すこと、arbitrary cross-nominal value conversion、generic Array/sum、CFG/effect/alias／ref/ptr privilege、source-visible lifetime、general public ABI/FFI、module visibility／ordinary-safe library APIを開かない。旧DI-001/006/007/009–014/017をKEEPし、**INTENTIONALLY EXTENDするのは閉じたsource-unit共存だけ**。実装のparser・registration・issued-owned/public validator・dual-C17/native適格性は**別々の検証gate**であり、未対応なら偽証拠・partial Cなしに拒否する。P #746の二系統は実際にはparser `AVS-DECL-PROFILE`で停止し、混合のCHECK/native安全性は**未検証**。§4.2 Gate EのCoordination審査後、CURRENT_SPECの明示的なmain採用時にのみnormativeとなる。Value Strategy §1.1のauthor＋ordinary-safe callerのUB防止監査依存閉包改善も未測定であり、Product GO PAUSED・H1 HOLDを変更しない。

**正本差分位置:** このrevision-introductionと§16.3.8のみがDraft17.33から新しく選定するbounded source ruleである。§16.1／§17.1の既存Tのfield source、§18.1a–cの各H callable profile、他の旧revision節を遡及変更しない。Ledger DI-018は非規範の履歴索引（CURRENT_SPECによるDraft17.34選択時にADOPTED / BOUNDED）とする。

## Draft 17.33 の主変更 — Issue #673: name-independent two-u8 nominal direct-field source（限定採用・CURRENT_SPEC 選択時）

**本revisionはCompiler/main `a0de7a86d04d00d75a2484dfed4184ccb177e06c`でcanonicalだったDraft17.32を直接継承する、source適格性だけの限定拡張である。** 適用authorityは常に当該branchの`CURRENT_SPEC.md`が指定するDraftで決まる。mainでの本規則の採用は本Draftと実装を同一統合PRでreview・mergeした場合に限る。P #671 / DRAFT PR #672の正規CLI・C17/native実測はProduction所有の有限実験証拠である。R #675は別途index 0/1のoriginal-root strict C17/nativeおよび5種のsource負例を有限に独立検証したが、一般soundness・private issuer-integrity・library APIを証明したものではない。§4.2の歴史照合ではDraft17.20のPair-only source選択を狭い初期gateとして保存し、Draft17.22の`@`／`::`分離とDraft17.23のcompleted H linkを維持する。

**source semantic delta:** §16.1／§17.1のdirect-local `Pair {left:u8,right:u8}`という**名前・field spellingによるeligible setだけ**を、§17.33限定の「completeな非再帰ordinary nominal、exactly二つの互いに異なるdeclared field、両者がexact core `u8`、型から導かれるCopy+Discardable」に拡張する。既存Pairはこの集合に包含される。別々の同型layoutのnominalは**異なるnominal型**であり、source field labelは実declared identity/indexへ解決する。元の一つのlive direct lexical rootとその従属field、Value/Occurrence dependency、incarnation、ValueFact、Change、scoped nonescaping ordinary `ref<write,u8>`を新規規則なく使用する。既存§17.4の`replace`は旧Copyを返し、target fieldとenclosing rootのcurrent factsだけを更新、disjoint siblingを保持する。両宣言field（index 0/1）をsource上で選択可能とする。P #671単独ではindex 0しかnative実測していなかったが、独立R #675でindex 1のstrict C17/nativeも有限に確認した。source適格性とbackendの一般的な実装coverage・soundnessは引き続き区別する。

**非目標・STOP:** 新しいoriginal root/child lifetime、Allocation／Storage／LifetimeDomain issuer、raw ptr/ref base、nested/general member、implicit dereference、read→write amplification、nonCopy aggregate、複数nominalの一般backend/ABI、general loan/CFG、public safe-library API、visibility/module enforcementを導入しない。現在は単一visibility domainであり、**全ordinary field writerは安全なlibrary不変条件を自動保護しない**。§28.6の将来のdefining-module-private representationとpublic/transparent選択肢を保持し、将来のnamed construction/destructuringを含めた同じvisibility policyを妨げない。安全な公開APIの監査・再監査依存閉包の縮小は未実証である（Value Strategy §1.1）。新たなissuer、general proof/field/loan機構、または独立検証での権限不整合を要する場合はCへHOLDを返し、言語規則に合わせて証拠を偽造しない。

**正本差分位置:** §16.1の概念例とactual-source境界、§17.1末尾「Draft 17.33」のsource規則を本revisionの追加とする。過去revisionの説明・Draft17.23の表は**その時点の履歴**として保持し、17.33を表す箇所のみ新規source集合を指定する。Ledger DI-017はこの限定source選択と過去の未merge候補の履歴索引であり、独立したnormative authorityではない。

## Draft 17.32 の主変更 — Issue #532 一つの真正な Option-backed Array4 source 構築

**本revisionは、選択済みDraft17.30を直接のベースとする独立したsource-only bounded revisionである。** 別ブランチの[PR #273](https://github.com/wakairo/NewLang_Compiler/pull/273)が提案するDraft17.31/DI-015は未統合かつ本revisionに取り込んでいない。これらのversionが番号順にすべて採用済みという意味ではない。適用authorityは常に `docs/reference/CURRENT_SPEC.md` が指す一つのDraftで決まる。

新しい製品方針[§1.2](../NewLang_Product_Value_Strategy.md)のNewLang-native低水準libraryの探索のため、[V #528](https://github.com/wakairo/NewLang_Compiler/issues/528)が選んだ「4つの常時liveな `Option<OwnedFrame>` envelopeを持つ元Array上のRing4」に向けて、**最初のsource構築経路のみ**を追加する。[M #529](https://github.com/wakairo/NewLang_Compiler/issues/529) / [M #530](https://github.com/wakairo/NewLang_Compiler/issues/530)のsource-first裁定を前提とし、元のC sourceの逐語的移植や、Raw-vacant slot claimの移植を成功要件にはしない。ただし現時点の`OwnedFrame`、非Copy要素移転、Ringのpush/pop、ordinary-safe caller APIは一切admitしない。

### 17.32.1 正確にadmitする閉じたsource profile

**Draft17.43 signpost.** This subsection describes the original four-None constructor profile. Upon selection of Draft17.43, §17.32.6 adds one initializer alternative within the same direct positional constructor. Apply the four-None-only descriptions below to the original profile and the §17.32.6 eligibility rule to its sibling. §17.32.5 continues to define the selected read-only access.

```newlang
fn main() -> unit {
    let slots = Array<Option<u8>,4>{
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None
    };
    unit
}
```

sourceで許可するのは、組み込みの**具体的** `Option<u8>` 型とそのpayloadless `Option<u8>::None` constructor、組み込みの具体的 `Array<Option<u8>,4>` 型、およびこの型のちょうど4要素からなる位置指定whole-value initializerである。 `4` は静的count型引数であって一般的なruntime numeric expression、generic inference、特化済みuser-defined type parameterではない。source `Array4OptU8` という別nominalや、別の4-field recordを新設しない。外側の`Array`と内側の`Option`はそれぞれcore組み込み型の型同一性に従う。

解析は、`Array<...>{ ... }` を認識した時点で**順序付きexpression vectorを持つ構築AST**を作る。parserは、式として構文上正しい3/5個や型の異なる4個のinitializerを単にprofile外として早期parser拒否せず、後続の型・要素数意味検査へ渡す。semantic checkerは、解決したArrayのcountが4、element typeがexact `Option<u8>`、initializer数がexact4、各initializerの型と値構築がexactly `Option<u8>::None` であることを要求する。各initializerはsource順（0,1,2,3）に一回ずつ評価し、§4の通常のvalue-use/consumeに従って各indexのtyped whole `Option<u8>` valueを構築する。wrong 3/5 arity、`u8(1)`のelement type mismatch、variant mismatch、`Option<u8>::Some`のpayload無し等は、適切なsemantic/type/constructor拒否であり、ASTを別のnominal/associated call categoryにfallbackしてはならない。構文自体が不正なtoken/括弧は通常のparser errorでよい。

この**閉じたpositive profile**は、**4つのinitializer ASTがそれぞれ直接のqualified `Option<u8>::None` constructor expression leafである場合だけ**admitする。通常のtyped Option値であっても、`let n = Option<u8>::None` の後に `{n,n,n,n}` と渡す別bindingや、`None`を返すblock/callで包んだ要素式はこの限定source profileの対象外であり、別途admitされるまでは構築全体をsemantic source-eligibility段階で拒否する。ordered expression vectorをparserが保持することと、positive profileが任意のtyped value-flow initializerを認めることは別である。一般的な`Option<T>::Some(payload)`や`Array<T,N>` source型引数、他のN、任意のuser-defined generic型、type-directed省略`None`、all-None intrinsic、`array_element` source、添字、ref/ptr projection、`consume_array` source、Arrayのpartial move、`Ring`メタデータは追加しない。§26.3の`SumType::Variant` punctuationと既存`@`/予約済み`.`は変えない。

後続Draft17.42をreview済みprotected mainのCURRENT_SPECが選択する場合に限り、§17.32.5のread-only sourceが上記element access除外の一つの例外となる。initializerの適格性、一般Array/Option値のsource選択その他の除外は本例外によって拡張されない。

### 17.32.2 value、元root、初期化と終了

**Draft17.43 signpost.** The per-child None facts and absence of a Some payload occurrence below describe the original four-None case. Apply the same whole-value placement, fixed child, atomic initialization and normal scope-end rules to §17.32.6, with the actual current variant and conditional payload presence or absence for each child as specified there.

全体のinitializerは、**一つのaggregate semantic value**を作り、受け手であるlexical `slots` の**一つの最終的なlive original Array placement/root**へwhole-valueとして配置する。値計算の一時packageと、liveなoriginal lifetime-root/placeは別物である。in-place生成が可能でも、独立した中間live Array root、4つの独立top-level original roots、4つの独立したAllocation/LifetimeDomain/Storage grantsを発行しない。受け手localのimplicit governing domainと現在の実際のbacking/placement relationを維持し、`R_array/O_array/inc_array`と4個のdistinct fixed dependent subobject projection `element[0..3]`を生成する。各elementはそれぞれliveな`Option<u8>::None` value factを持ち、`Some` payload conditional occurrenceはない。独立したelement lifetime root/ownerではなく、すべて元Array rootに従属する。

ここでの「元Array rootが1つ」は**この直接constructorの最終lexical受け手一つあたり**を指し、全プログラムでArray rootが一つという制約ではない。§4のordinary Copyが許される具体的な`Array<Option<u8>,4>`を、将来の合法なsource value-useで`let b = a`として別localへ受け取るなら、`b`は別の実際のplacement/root/incarnationと4つのfresh fixed child identitiesを持つ。`a`の原placement、child ProjectionId、ptr provenanceを`b`へ複製・再結合してはならない。Copyはvalueを複製できてもlive original root/Allocation/Domainを複製する権限ではない。この説明は新しいCopy-binding source profileやindex projectionをこの節で追加するものではない。

Array whole-value constructionはsemantic上atomicなfully-live resultであり、partial initialized Arrayのsource-visible stateを作らない。対象の4×None caseはfallible effect/nonCopy ownerを伴わず、ordinary `Copy`/`Discardable`は`u8`/ `Option<u8>` の静的性質から導かれるため、scope末尾の`slots`の通常終了は合法である。**将来の** `Array<Option<OwnedFrame>,4>`の`None`も、payload型がnonCopy/nonDiscardableなら全OptionとArrayは依然nonCopy/nonDiscardableである。その時点で明示的な全値消費/返却/cleanupのsoundなsource規則を別途選ばなければならず、今の閉じたNone caseから暗黙Drop、Copyの特例、partial-move、失敗時のowner破棄・refund権限を作らない。§18.6のwhole-value moveのdestination placementはfresh incarnationであり、永久のpin/元slotの外部安定address保証は選択しない。

### 17.32.3 source-issued owned証拠と将来のC17忠実実装の最低条件

**Draft17.43 signpost.** The current None facts below describe the original four-None case. For the §17.32.6 sibling, require source-issued evidence of each child's actual current variant and either the actual u8 payload and its conditional occurrence or the absence of an active payload, in addition to the same original, child, initializer, validation and physical-carrier obligations.

後続compiler実装には、**このsourceから導出した**具体的Array/Option型ID、4個のinitializer source/value-use、ちょうど1個の最終original Array root/backing/incarnation、4個のdistinct fixed child ProjectionId/current `None` facts と親root関係を、source ASTの終了後も検査できるowned証拠で発行することを要求する。敵対的入力を含むpublic validatorは元root重複・child付替え・型/count不一致・source origin偽装・既に終了したincarnationを拒否し、証拠が無ければC17生成前にfail closedとする。host fixture `seed_root`、別rootの4つのC locals、単なる数値一致では真正なsource authorityと認めない。

実物理native検証へ進む場合、生成C17は**一つの元Array carrier**の連続する4個の**full `Option<u8>`表現**を用い、隣り合うelement startのstrideはtarget上の`sizeof(Option<u8>)` とする。tag/payload幅・Noneのbit pattern・foreign ABIは§26.5どおりopaqueであり、zero fillによるNoneの偽装、`sizeof(u8)`strideの仮定、元Arrayと無関係なC fixtureは拒否する。元Arrayがsource関数内でliveな間の物理同一性はpassive observerで確認する。index=4のbounds負例やelement loan/read、Result/OwnedFrame/Ringのnative PASSは、**別source profileが実際にadmitされた後だけ**検証可能であり、本source選択の実証には数えない。

### 17.32.4 履歴整合性・非目標・費用停止

歴史照合：DI-001の`::`、§25/§26のArray/Option、DI-008の`consume_array` semantic intentを**KEEP**。DI-002のdefining-module privacy、DI-005のgeneric primary/`Self<T>`、DI-006/007の一般loan/ptr/ref projection/array indexingは**DEFER**。既存semantic coreを**INTENTIONALLY REPLACEしない**が、この1つのsource type/constructor eligibilityは限定拡張する。All-None intrinsicも**DEFER**して将来禁止しない。DI-016は本source選定の履歴索引であり、canonical authorityではない。

一般的なuser generic/trait/monomorphization、raw-Storage/heap owner claim、source `unchecked`、opaque library/module、FFI/concurrency、dynamic index/ref、Ring本体がこの閉じたprofileの実装に不可避と判明したら、追加機構を自動採用せずfirst barrierで**HOLD**しCoordinationへ戻す。将来の`Option<OwnedFrame>`やN=0を語義上不可能にする特例を導入してはならない。この文書は**source意味論の選定**であって、対応compiler SOURCE/CHECK/public checked-owned/C17/native、authorとordinary-safe callerの監査依存閉包の縮小、Product GOの成功宣言ではない。

### 17.32.5 Draft17.42 — one same-scope typed read of a selected Array4 element

**Status / scope:** PROPOSED (unmerged) before reviewed protected main adoption and CURRENT_SPEC selection of Draft17.42. When selected, this subsection is the sole additive exception to the earlier §17.32.1 element-access source exclusion. §§25.1–25.2, 4, 11, 13.5a, 13.7–8, 17 and 26 retain their existing meaning. No new general projection, issuer, lifetime or ownership rule.

**Draft17.43 signpost.** Draft17.43 carries forward the selected §17.32.5 read; it remains the sole additive element-access exception to §17.32.1. The four-None constructor description below is the original case. In the §17.32.6 sibling, local_name may also resolve to an otherwise eligible original constructed with one Some leaf under that subsection. Apply this subsection's same lookup, typed operand, bounds, one-target/one-loan/one-access, use-context and nonescape rules to either case.

#### Exact eligible source and lexical contexts

The existing §17.32.1 direct positional constructor with exactly four immediate qualified Option<u8>::None initializers remains unchanged. In the existing closed ordinary source unit, use one of its genuinely live original lexical Array<Option<u8>,4> locals. The unit may contain the already admitted one or two independent direct constructors; this extension selects only one target original, one read loan, and one new element-read occurrence in the unit. Two separately initialized live originals are allowed for the root-identity contrast below; no Array Copy binding is required or newly selected.

Use the existing §13.8 lexical form:

    loan_read(local_name) { |ref_name| ... }

where local_name resolves to the actual Available, current live, directly constructed original local of exactly Array<Option<u8>,4>. The existing implicit lexical stability loan creates the ordinary nonexclusive ref_name : ref<read,Array<Option<u8>,4>>. The body is evaluated exactly once as a lexical block, not a callable. No implicit borrowing of a value operand is admitted.

The following productions specify the positively eligible nested read source after successful contextual dispatch and operand checks; they do not restrict initial syntactic candidate recognition (see Lookup and source eligibility below). No new globally reserved words:

    bounded_array4_projection :=
        'array_element' '(' ref_name ',' usize_literal ')'
    bounded_array4_read :=
        'read' '(' bounded_array4_projection ')'

Here usize_literal is an already valid explicit typed decimal usize literal, usize(k), not an arbitrary index expression. The semantic index k is its actual checked mathematical value. The permitted uses of bounded_array4_read are (1) the direct scrutinee of an exhaustive ordinary by-value match in the same loan body, with both None and Some variants handled under §§26.9–13 and ordinary already-selected scalar (u8) arm/result rules, or (2) an expression item with an explicit semicolon discarding the Copy+Discardable Option value in the same body. No standalone Option binding/return, no independently bindable projection ref, no arbitrary nested consumer/callee, no borrowed match of the projection itself, no crossing the parent loan boundary. Other source in the witness must satisfy its existing selected rules.

For example:

    fn main() -> unit {
        let slots = Array<Option<u8>,4>{
            Option<u8>::None,
            Option<u8>::None,
            Option<u8>::None,
            Option<u8>::None
        };
        loan_read(slots) { |r|
            let observed = match read(array_element(r, usize(1))) {
                None => { u8(17) },
                Some(v) => { v },
            };
            observed;
            unit
        };
        unit
    }

The alternative explicit-discard body is:

    loan_read(slots) { |r|
        read(array_element(r, usize(1)));
        unit
    };

Names slots, r, observed and v have no special semantic meaning. The selected index is not restricted to the example index 1.

#### Lookup and source eligibility

The spelling loan_read(local_name){|ref_name|...} retains the existing §13.8 contextual lexical loan category and body grammar; this subsection adds only the Array4 operand eligibility. An ordinary call named loan_read without that lexical loan body is not reclassified by this rule. Do not globally reserve loan_read, read or array_element. The existing source categories and their lookup rules outside this subsection remain unchanged.

For the new nested read expression, retain ordinary lexical lookup, including shadowing (§18.1/§21.8), separately for the two call names. An existing ordinary declaration/binding found by lookup is not treated as absent merely because it is not callable, has the wrong arity/type, or fails its applicability check. If either name resolves to an ordinary binding, do not select this new coupled core form: resolve the ordinary call/binding by its existing rules; the other name gets only its independently already-admitted interpretation. Do not silently fall back from an invalid ordinary call to the core operation or use an ordinary function named array_element as proof of a privileged projection. In particular a shadowing read does not enable a standalone core array_element in its argument, and a shadowing array_element does not enable the new core read on an arbitrary returned ref.

For contextual candidate recognition only, recognize the syntactically well-formed unqualified call shape read(array_element(E_base, E_index)) (outer one argument, inner two arguments), in the existing same-loan-body direct match-scrutinee or explicit-discard expression-item context described above. E_base and E_index are ordinary parsed expression operands, not yet constrained to ref_name or usize_literal, and neither their static types, literal form, value/bounds nor proof of access is a condition of this structural recognition. This is a candidate shape, not an additional positively eligible source grammar, a general projection operation, or authority to evaluate the operands. Retain the ordinary lookup and shadowing rules of the preceding paragraph separately for read and array_element: only when neither resolves to an ordinary binding may this recognized candidate select the new bounded core interpretation. If either resolves to an ordinary binding, keep that ordinary interpretation and the independently already-admitted interpretation, if any, of the other name; failed ordinary applicability does not reopen the core candidate. Once selected, the core interpretation is likewise not replaced by another interpretation on failure. For the new Array lexical loan category, preserve the existing distinct loan-body form; if an existing ordinary lookup interpretation of that form is selected, it is not converted to a core loan when it fails. No new general builtin-first, overload, namespace or associated lookup rule. If the old source categories cannot be preserved under this bounded dispatch, HOLD for M/C rather than introducing a global name rule.

After core interpretation selection, statically check the actual operands and access under the existing rules: the required parent static type is exactly ref<read,Array<Option<u8>,4>> and the required index static type is usize. An invalid operand type (including u8(1) as the index), base type or read mode is a semantic type/access rejection, not a failure to recognize the candidate. Existing literal validation applies (an unrepresentable usize literal is rejected, not wrapped/truncated). The positively eligible source must then satisfy the ref_name and usize_literal forms above, the one-original/one-loan/one-access and use-context fences, and all existing provenance/scope/applicability conditions; a well-typed nonliteral index is SOURCE_PROFILE_UNSELECTED, even if its value is known or its bounds provable. This does not assert that general dynamic indexing is unsafe. For an otherwise eligible representable explicit usize(k) literal, use the actual mathematical index k and require k < 4 by semantic bounds checking, not by enumerating 0,1,2,3 in the grammar; k >= 4 is rejected before executable access or C17 emission. The parser retains well-formed operands for these later checks. Malformed tokens/delimiters may remain syntax errors. These distinctions specify the classification of the otherwise valid single-fault examples, not a new diagnostic priority for compound invalidities or other source names/shapes. All other cases follow existing semantics and source-eligibility rules.

#### Typed projection and read semantics

After the actual parent ref has been resolved, require its static type exactly ref<read,Array<Option<u8>,4>>, actual live parent loan, correct original lexical root/backing/incarnation/governing relation and read access. Evaluate the actual parent-ref use and actual typed index once, in existing source evaluation order. The source index must satisfy 0 <= k < 4, using the already selected usize type and the compile-time count of that very Array type.

Under §25.2 derive exactly ref<read,Option<u8>> to the already existing fixed child at index k of that parent original. Bind the result to the actual parent ref/loan, parent placement/root/incarnation, its fixed indexed child identity/ProjectionId and corresponding current typed place. Equal bits, equal None values, equal numeric IDs in different worlds, a host-seeded root, or another original of the same type are not proof of that relation. The projection inherits relevant scope/semantic/backing dependencies and does not mint new root/incarnation/Allocation/Storage/Domain, write/exclusive/noalias or lifetime-ending authority. The child is not an independently lifetime-rooted object.

The immediately enclosing read is the existing ordinary Copy of the current semantic value package of that exact child, with static result Option<u8>. It is not a construction of Option<u8>::None chosen from initializer syntax instead of the access. Deps(copy(V)) = Deps(V) under §13.5a; never erase a dependency merely because the type or current variant is Copy/None. The by-value match dispatches once on that read result, preserving §26.11 exhaustiveness, selected arm/value transfer, both-arm static checking and normal joins. The None arm is the reachable variant in this particular initialized read-only profile; this is not permission to omit Some or infer arbitrary future Option contents from this example. The projected ref itself is used only for the read and cannot be stored, returned, passed to another consumer or otherwise escape the parent scope. The parent loan ends under §13.8 scope-exit compatibility, including the surviving packages/current state. No new mutation, Change/Reset, payload occurrence, implicit Drop, consume-out, or root termination results from the read. The original Array, its four fixed children and their current values remain unchanged.

For §17.32.6, the None-only reachable-arm sentence above refers to the four-None case. In the sibling, dispatch once on the actual current variant of the Copy read from the selected child. When that variant is Some, transfer its copied u8 payload to the Some arm binding; for None there is no payload to transfer. An initializer-derived constant cannot replace the checked access or its evidence. The read creates no new conditional payload occurrence in the original and conveys no borrowed authority over the original occurrence.

#### Explicit non-admissions and error classes

No general Array<T,N> construction, nonuniform initializer/Some construction, standalone Option binding/return, Array copy binding, general read(ref<T>) grammar, multiple new accesses, write/replace/exclusive, array_element_ptr, ptr/decay, arbitrary base or index expression, general span, consume_array source, raw backing, Ring, ordinary caller proof, module/ABI or new authority is selected. These source fences do not revise the general Provisional core or forbid future extensions, including N=0 and nonCopy element types. Do not count a SOURCE_PROFILE_UNSELECTED refusal as proof of an invalid semantic state. Within a selected operation, invalid bounds, actual wrong root/child/incarnation, ended/conflicting loan or dependency escape must be rejected by the corresponding semantic/authenticity rule. If an invalid state cannot be expressed in the closed source, test it at an appropriate existing checked artifact/validator boundary and label that evidence separately.

Upon selection of Draft17.43, §17.32.6 is the sole exception to the preceding nonuniform initializer/Some construction exclusion. The other exclusions and error classes in this subsection apply to that sibling.

**Draft17.44 signpost.** Upon selection of Draft17.44, §17.32.7 adds the sole further loan/write exception to the exclusions above. It applies only to the direct exhaustive scalar match and its separately live local nominal destination. The existing Array projection and read, ordinary lookup and rejection layers, explicit-discard alternative, historical controls and remaining exclusions keep their scope.

#### Source-issued evidence and physical correspondence

The §17.32.3 source-issued original Array/child evidence must connect to this access: actual source parent binding/ref/loan, concrete type/count, original root/incarnation/backing, actual typed index/bounds, exact fixed dependent child and current package, projection/read/result def-use, normal scope close. Retain and validate these relationships from the authentic source. Reject missing evidence, parent/child/index substitution, other original/world substitution, fabricated None instead of a read receipt and expired scope/authority. This requires reuse/extension of the existing evidence contract, not authorization for a new trusted root/authority issuer. If a new issuer/trusted authority or broader semantics is required, HOLD for Coordination.

The actual C17 representation remains one contiguous Array carrier per original, of full Option<u8> elements with target stride sizeof(Option<u8>). The physical access denotes the actual source-selected element of that same carrier; no replacement by an unrelated C field, u8-sized stride, fabricated external Array or detached constant. This does not prohibit observationally equivalent optimization of the checked read; it does not promise a volatile load or impose an ABI/tag/payload offset.

At later validation, separately vary the in-bounds index of the same original (e.g. 1 versus 3) and the original of the same index (two independent already-admitted direct constructors, choose A versus B with index 1). Keep one selected access per source. Both results are None, so output equality/exit0 alone cannot certify projection. Require correct source→checked/owned→actual emitted operand/def-use and an appropriate passive observation of the actual access/projection operand against the live original carrier and its element address, with the full Option stride. An observer reporting only a separately calculated expected address does not observe the access. Unmodified generated C/native and observation derivative are separate evidence; if optimization removes the access or the actual operand is not observable, record NOT_OBSERVED / OBSERVATION_LIMIT, not a claimed observed load or general wrong-code. The source/owned distinction must still be validated. No deliberate unsafe native negative, new guest mutation or Some initializer merely to make values distinct. Preserve original observations, negative bounds/source/validator evidence, relevant old constructor regression and actual reached failure/rollback/no-clobber. Implementation and independent F/R evidence require separate C release.

The preceding “Both results are None” statement and the restriction on using a Some initializer merely to make values distinct apply to the historical four-None read controls. Preserve those controls. For the §17.32.6 sibling, additionally authenticate the actual current variant and either its active source-derived payload or payload absence on the exact original child read. Trace that package through the Copy and, when matched, to the actual arm and its result. Equal display values or equal exit status cannot identify the arm. The separate raw/observation evidence and observation limits above apply to both cases.

The function-shaped spelling reuses the §25.2 / M #513 projection model and existing lexical loan/read style. General bracket or @index spelling, general span/decay and expanded Array source remain open to later design. A fixed record, a constant None or a span requiring a separately unselected producer is not a substitute for this original Array access. The full core and historical alternatives remain unchanged outside this exception.

### 17.32.6 Draft17.43 — one present literal in a selected fixed Array

**Status and scope.** PROPOSED (unmerged) until independent review, protected main adoption and explicit CURRENT_SPEC selection of Draft17.43. Upon selection, this subsection adds the bounded constructor sibling below. Sections 4, 11, 13.5a, 13.7–8, 17, 25 and 26 govern value use, loan, child, representation and match as before. The previously selected four-None constructor and the exact read in §17.32.5 remain available.

#### Source and ordinary failure layers

For each of the one or two independent direct positional `Array<Option<u8>,4>` constructors in the already eligible closed source unit, require exactly four immediate initializer leaves, in positions 0 through 3. Each is the qualified `Option<u8>::None` constructor, except that zero or one position per constructor may be the immediate qualified constructor expression `Option<u8>::Some(u8(n))`, where `u8(n)` is an ordinary already-valid explicit typed decimal `u8` literal. Any position may contain that one Some leaf. The source identities and count of the original lexical locals follow §§17.32.1–.2 and .5. Literal value, initializer position and binder spelling introduce no additional admission condition. The constructor may be used without a read.

Retain the ordered initializer expression vector in the Array construction AST. After ordinary syntax, constructor resolution and type checking, apply the bounded initializer eligibility above. Retain semantic arity checking for a syntactically valid vector of three or five elements, ordinary type checking for a wrong element or payload type, and ordinary §26.3 constructor checking for a wrong variant or missing Some payload. Apply existing literal validity, including range, without narrowing or wrapping the value. Use the ordinary syntax and constructor rules for malformed or excess constructor arguments. This profile introduces neither a fallback to another interpretation on failure nor a diagnostic precedence for multiple simultaneous faults. In otherwise well-typed source, two Some leaves in one constructor, a Some payload from a binding/block/call or other nonliteral expression, and an initializer supplied through a standalone Option value, binding, block or call are outside this bounded source profile.

A use of the §17.32.5 nested read still requires the actual eligible original as the one target, its ordinary lexical read loan, the one actual in-bounds typed literal index and the exact current child at that index. Retain its ordinary name lookup and semantic rejection layers, including semantic bounds for an otherwise eligible representable `usize(4)`, a type rejection for a `u8` index, and the source fence on a well-typed nonliteral index. Keep both selected same-loan use contexts: direct scrutinee of an exhaustive by-value match and explicit expression-item discard. A missing or duplicate arm in a match is rejected by the ordinary exhaustive match rules.

#### Whole placement, conditional payload and Copy read

Evaluate each initializer once in source order as in §17.32.1. Initialize one whole lexical original per constructor with four distinct fixed, live, dependent Option child places. Each child has its actual current variant. Within the child whose variant is Some, §26.6 supplies the conditional occurrence of its actual source-derived `u8` payload, subordinate to that child and the original Array. A None child has no active payload occurrence. Place and initialize the whole value under §§17.32.2 and 25.1 without a source-visible partially initialized Array. The static Copy and Discardable properties follow §26.4 in either variant; in the absence of a conflicting scope obligation, the ordinary lexical end is legal. This clause grants no separate child or payload root, Allocation, Storage, Domain or owner authority.

Within the selected loan, derive the read projection from the actual original's live read ref and the actual typed index under §§17.32.5 and 25.2. Copy the current Option package of that exact child with `Deps(copy(V)) = Deps(V)`. If used as a match scrutinee, evaluate it once, check both arms and execute only its actual variant's arm. Some supplies the actual copied `u8` to the fresh arm binding. None supplies no payload. Copying the value does not provide a reference to, or the borrowing authority of, the original conditional occurrence. Match results follow ordinary scalar and join rules. If explicitly discarded, the source still has the same checked read and Copy semantics.

Close the ordinary read loan under §13.8 with its dependency obligations satisfied. Preserve the same live original, all four current child identities, their current values and the original payload occurrence through the loan close, as applicable. This access introduces no write, Change/Reset, partial move, consume-out, authority amplification or root ending.

#### Source evidence and implementation correspondence

Reuse the §§17.32.3 and .5 source-issued owned evidence requirements. Relate, for each original, its exact Array and Option types and count, the actual ordered initializer expression/value use at each position, the actual final lexical root/backing/incarnation, and each exact dependent child/ProjectionId and current package. Require each current variant and its active payload value and conditional occurrence, or payload absence for None, to agree with that chain. When there is a read, retain its actual source parent binding/ref/loan, access mode, index/bounds, exact child/current package and projection/Copy/use def-use through the same loan's normal close. For a match, relate the current variant to the selected arm, and the Some Copy to the arm binding and any subsequent use of its value. Equal scalar, variant or numeric identity values alone do not prove these relations. Reject missing evidence and substitutions of origin, incarnation, parent, child, index, variant or payload, as well as forged initializer/read evidence, wrong worlds and ended or conflicting authority. Fail closed before C17 on missing or invalid required evidence.

For later implementation evidence, require one actual contiguous carrier of four full `Option<u8>` representations per live original, with adjacent element starts separated by target `sizeof(Option<u8>)`. A selected projection/read denotes the actual indexed element of that carrier. The target-private representation must realize the actual variant and, when active, its `u8` value. Do not access an inactive payload. No tag value, tag width, payload offset, None byte pattern or ABI is specified. Preserve the checked source-to-owned-to-C correspondence and the actual operand and use. Observationally equivalent optimization is allowed; an optimized-away or otherwise unavailable operand or branch is an observation limit.

Keep unmodified strict C17/native behavior separate from a passive observation derivative. Where observable, capture the actual projection/read operand against the live original and its full Option stride, and the actual executed arm and active payload before a scalar fallback can erase their distinction. An expected address, reconstructed branch, display value or exit code alone is insufficient. Preserve earlier all-None controls, bounds/source/validator refusals and actually reached rollback/no-clobber checks. If the required relation needs a new trusted issuer, a broader semantics or undecided evidence assumptions, HOLD for Coordination. Compiler implementation and independent verification require separate release.

#### Representative source and limits

```newlang
fn main() -> unit {
    let a = Array<Option<u8>,4>{
        Option<u8>::None, Option<u8>::None,
        Option<u8>::Some(u8(67)), Option<u8>::None
    };
    let b = Array<Option<u8>,4>{
        Option<u8>::None, Option<u8>::None,
        Option<u8>::Some(u8(143)), Option<u8>::None
    };
    loan_read(a) { |r|
        let display = match read(array_element(r, usize(2))) {
            None => { u8(67) },
            Some(v) => { v },
        };
        display;
        unit
    };
    unit
}
```

The selected `a[2]` child gives the Some arm payload 67. In a separate run, changing only the loan operand to `b` gives the Some arm payload 143 from the same index of another original. Changing only the index to 1 gives the None arm of the same `a`. Substituting a None initializer at `a[2]` gives the None arm at the same original source site and index, with the same scalar result 67 as the first Some case. Independently moving the single Some initializer and the read index to another in-bounds position exercises position independence. These are separate one-access source cases. The match arm and the active Some payload remain separately observable from the scalar display result under the evidence requirements above.

This clause selects local whole construction and the existing in-scope use of its read. Defer runtime receipt of a caller-provided Array, a caller-visible presence/value result, external input owner proof and caller destination effects. No standalone Option binding or return, Array Copy binding, general Array or sum source, additional read or loan context, dynamic index/ptr/span, write/replace, consume-out, module/ABI or new owner/issuer rule is selected. Future admissibility of these forms, broader typed initializers, other counts including zero, and nonCopy elements remains open. Apply the §17.32.4 cost stop at the first such required boundary.

**Draft17.44 signpost.** Upon selection of Draft17.44, §17.32.7 adds one local nominal destination and one existing direct-field loan and `replace` in the actual Some arm. The initializer, single Array read, ordinary scalar arms, surviving input and excluded caller ingress, result and effects retain their scope. The remaining exclusions and §17.32.4 cost stop apply.

### 17.32.7 Draft17.44 — one local Some-arm destination update

**Status and scope.** PROPOSED (unmerged) until independent review, protected-main adoption and explicit CURRENT_SPEC selection of Draft17.44. Upon selection, this subsection adds one alternative within the bounded ordinary source unit. The alternative uses the existing §§4, 11, 13.5a–b, 13.7–8, 16, 17, 18.1, 19.1 and 25–27 rules.

#### Eligible local form

In the same semantic unit, admit one complete nonrecursive ordinary nominal declaration with exactly two distinct declared core-`u8` fields and derived Copy and Discardable. In one ordinary registered non-generic zero-parameter `unit` function body, require one direct lexical original `Array<Option<u8>,4>` initialized under §§17.32.1–.2/.6 and one separate, independently whole-initialized, Available and live direct lexical original `dst` of that nominal. Both originals are initialized in that body. The destination is live before the read loan starts and through its close. Check the body under its exact registered signature and the existing definition-time rules.

Apply §17.32.5 to one actual live lexical Array read loan and its one `read(array_element(r, usize(k)))` as the direct scrutinee of an exhaustive by-value match. Preserve the actual typed in-bounds literal index, ordinary contextual dispatch, ordinary lexical lookup and shadowing, and both-arm static checking. Both arms yield ordinary scalar `u8` locally in the read-loan body. The actual Some arm binds the actual copied payload `v`, evaluates one `loan_write(dst@F) { |w| replace(w, v); unit }` expression item under §§17.1 and 19.1, then yields `v` after that write loan closes. The actual None arm yields an ordinary `u8` fallback without a destination loan or Change. Execute only the arm selected by the actual read result. The match result stays local to the read-loan body. The ordinary write-loan result is `unit` and the old `u8` package from `replace` is discarded as an ordinary expression item within that loan.

#### Actual source authorities and one Change

Authenticate the actual Array source binding, live original, read binder and loan, typed index, and current fixed child and package under §§17.32.5–.6. Require that child's actual Option Copy to determine the selected arm and, in Some, trace the actual payload from that Copy to the fresh `v` and its use as the incoming package at `replace`. The projection retains its read-loan dependency. The Copy and arm value flow carry the package's dependencies without granting borrowed authority to the original payload occurrence.

From the actual `dst@F` operand resolve the live destination's exact nominal, binding, source-issued original root, backing and governing relation and incarnation. Resolve `F` in that nominal to its declared index 0 or 1, opaque ProjectionId, exact fixed dependent child and current incarnation and pre-write `ValueFact`. Establish from these actual placements and child relations that the destination child is disjoint from the Array and its selected child and active payload as applicable, and that the other destination field is a known-disjoint sibling. The resolved field in the source determines the child. Either declared field may be chosen in a separately eligible source. Equal types, bytes, names or displayed identifiers alone confer no origin or disjointness.

Require ordinary write access and the fresh, live, scoped and nonexclusive `ref<write,u8>` issued as `w` by the actual `loan_write(dst@F)`. Prove that this binder designates that exact child and that the actual first operand of `replace` uses it. Apply §17.4 to the actual incoming package and the pre-write current package. The incoming package, with its dependencies, becomes current at that same child. The exact displaced package is the `replace` result and survives the transition up to its later explicit discard. Check all surviving packages under §§13.5a–b, including the displaced result and incoming package. Reject a Change that invalidates a required surviving dependency.

A successful write has precisely one `Change(F)` and refreshes the selected child and its ancestor current-value facts by ordinary composition. The fixed child is scalar `u8` and has no conditional descendants to reset. Both originals and their fixed child identities/incarnations remain live. Preserve the destination sibling's package and current fact, the Array's current value and all four fixed current children and their values, and the original active payload occurrence when one exists. None has zero destination-write loan acquisitions and zero Changes. Its original destination child, ancestor and sibling facts remain current.

#### Scope compatibility, normal join and evidence

At write-loan normal close, check its `unit` result, the still-live `v` and all surviving packages and current memory, including the actual installed destination child package and enclosing state, against the ending scope. End the write ref and its hidden stability loan before the Some arm continues. At each normal arm exit apply ordinary compatibility to the surviving scalar result and all other surviving packages and current memory against the ending arm scope. Under §§13.5a, 26.24–25 and 27.3, check the result type and compatible surviving availability and liveness. Join the scalar and destination current-value state and dependencies along their same actual Some or None incoming edge. Preserve the updated child and composed ancestor facts on the Some edge and the original child and ancestor facts on the None edge, with the same protected sibling and input facts on each edge. No write ref survives to the join.

At read-loan normal close apply §13.8 to its `unit` result and all surviving packages/current memory, including the actual destination child package and ancestor current state on each reachable edge. At both loan closes and the join, the surviving destination facts must refer to the same authenticated original and exact fixed child. Close the read ref and hidden stability loan before subsequent ordinary source uses. Copy, transfer and normal-result forwarding preserve their package dependencies. The literal packages in the representative witness satisfy the ordinary checks through their actual construction and value flow. A scalar type or an equal scalar result provides no scope proof. Reject dependence on an ending scope in any surviving package, including the installed destination state. Reject or fail closed where required identity, access, currentness, survival or the sound normal join cannot be established by the existing rules.

Keep the source-to-current-child, Copy, arm, actual incoming package, destination operand, old result, Change and post-state relations through their actual scopes. Use the existing §17.32.5–.6 source-issued and physical correspondence for the one Array read, including its full `Option<u8>` carrier and target stride. Later evidence must connect the authentic selected arm and destination child to the actual Change count and surviving state. Equal display, final bytes and independent expected addresses alone do not establish those events or identities. Apply the existing physical observation limits.

#### Exclusions and cost stop

The exception is the exact local pairing and Some-only operation above. Carry forward both existing §17.32.5 use contexts and their controls. This alternative leaves deferred wider mixed-unit or function/callable profiles, extra read or loan contexts, general field/read/ref/ptr projection, arbitrary operands, dynamic index/ptr/span/decay, a write loan to the Array or to a different destination shape, additional or alternative writes, exclusive/noalias, borrowed match, reference escape, consume-out, raw backing and Ring. Retain the existing limits on broader initializer/Some and general Array/sum source, standalone Option binding/return, Array Copy binding, general counts and nonCopy elements. Caller ingress, caller-provided input ownership, caller destination effects, caller-visible tagged or other result, ABI/module visibility, new lifetime/root/owner/issuer powers and library policy stay deferred. The join is the existing ordinary semantic relation and adds no source-visible result encoding.

Use ordinary syntax, contextual lookup, type, bounds, scope, access and authenticity checks at their existing layers. A well-typed shape outside the closed alternative is a source-profile refusal. Inside an otherwise eligible shape, a fault in the actual operand, loan, dependency or evidence has its corresponding existing rejection. Preserve these distinctions without a new diagnostic precedence. Apply the §17.32.4 cost stop if the required correspondence or ordinary closure cannot be established within the bounded source or if it requires new authority, broader source or semantics, or a different production scenario.

#### Representative source and refusal

```newlang
struct DecodeTarget { mode: u8, neighbor: u8 }

fn witness() -> unit {
    let slots = Array<Option<u8>,4>{
        Option<u8>::None, Option<u8>::None,
        Option<u8>::Some(u8(67)), Option<u8>::None
    };
    let dst = DecodeTarget { mode: u8(19), neighbor: u8(91) };
    loan_read(slots) { |r|
        let display = match read(array_element(r, usize(2))) {
            None => { u8(67) },
            Some(v) => {
                loan_write(dst@mode) { |w|
                    replace(w, v);
                    unit
                };
                v
            },
        };
        display;
        unit
    };
    let mode_after = dst@mode;
    let neighbor_after = dst@neighbor;
    mode_after;
    neighbor_after;
    unit
}
```

Change only the index-2 initializer to `Option<u8>::None` for the paired case. Predict local display `67` in both. In the Some case predict one real destination loan, one `Change(mode)` and the post-close Copy results `(67, 91)`. In the None case predict no destination loan, zero Changes and `(19, 91)`. The Array original and every fixed child's current value and identity survive unchanged through its loan close within each case. The Some case preserves the original active payload occurrence. Both Copy reads resolve the actual live destination and respective children after that close.

For the single-fault refusal, move exactly `replace(w, v);` to immediately after the closing `};` of the inner loan, leaving the use of `w` and all other source fixed. If ordinary scope checking reaches that use, `w` is out of scope and must be rejected. A closed-profile refusal that precedes scope checking is a separate result. A genuine source choice of the other eligible field changes the witness contract. An evidence claim for that other field when the source selects `mode` fails authenticity. All these outcomes are predicted.



## Draft 17.30 の主変更 — Issue #234 five-original-root three-field SOURCE substrate

**ADOPTED / CANONICAL:** independently [ACCEPTED PR #235](https://github.com/wakairo/NewLang_Compiler/pull/235) and merged on Compiler `main`. Add a closed same-H
five-static-fallible-site nested main and one H declaration with exactly
three separate fixed `next`, `prev`, `child` pointer links plus `payload:u8`,
with existing mode-preserving `ref@field` and current-value/occurrence
transitions. This source-only admission constructs the faithful fixed
cJSON *pre-detach* graph of five independent original allocated roots
and seven link facts, then explicitly releases all five originals.
No B detach/adoption, general allocator/owner API, core lifetime
change, compiler/native/Lean work or North Star PASS follows.
Only §3.2b is newly adopted as a bounded source alternative; old narrower forms remain.

## Draft 17.29 の主変更 — Issue #214 bounded two-H durable LiveTail custody

**ADOPTED / CANONICAL:** independently ACCEPTED in Compiler [PR #215](https://github.com/wakairo/NewLang_Compiler/pull/215) and merged into `main`; `CURRENT_SPEC.md` selected Draft 17.29 at that merge; the current canonical Draft is 17.30. This bounded source rule selects one further exact same-unit/same-H source path
AFTER the existing Draft17.28 §18.1b physical head-link detach and original
still-live tail LiveTail return. One separately named known-direct recipient
takes exactly that original nonCopy LiveTail by value, inserts it into a
caller-owned ordinary live Option<LiveTail> local by scoped nonexclusive write
ref, and returns unit **without ending or freeing the tail**. Later, after
recipient return and a fresh loan, the caller moves the complete exact same
original live owner value out, uses the already selected terminal receiver to
end/deallocate the tail, and separately releases the head. This adds neither
a third allocation nor an H field. No general owner/container, RAII, effect,
layout/ABI, indirection or cJSON product validation is selected.

The type Option<LiveTail> remains nonCopy **and nonDiscardable even at None**.
A bounded proof-checked *known-None consuming match* exception is therefore
necessary for two **exact** source locations. It is NOT an implicit drop or
general relaxation of §26.11 exhaustiveness. See §18.1c.

## Draft 17.28 の主変更 — Issue #203 bounded live detached tail nonCopy owner RETURN

This candidate adds exactly one closed, same-unit, known-direct source route for
**detaching head H_h.next from Some(ptr_t) to None inside the returning
function using a caller-supplied head D_h-scoped write-ref**, then returning
a STILL LIVE H tail's original Allocation(R_t) and LifetimeDomain(D_t)
alongside its Copy provenance-bearing ptr<H> via a compiler-registered nominal
LiveTail value. The producer may not end or free that H root. This selects an
independently definition-checked conditional LiveTail construction and a
source-proven **every-call** O/R/D match, plus a preserved result/whole-destructure
correlation. It does not mint a new owner, typed root, Storage, slot or domain.
A subsequent separate §18.1a receiver can release the same original H root
after return and explicit optional D-matched reloan; main independently releases
the head. Same two nested fallible allocations and their 0/1/2 original
responsibilities; no third H, new policy, RAII, general owner API or backend
authorization. This is a candidate, not normative until independent Coordination
review/merge. Exact source positive/negative cases: §18.1b.

## Draft 17.27 の主変更 — bounded ordinary known-call typed-owner applicability (Issue #194)

Draft17.27 explicitly selects a **compiler-inferred, every-known-callsite-proved
relational applicability rule** for one ordinary non-generic receiver function
that consumes an existing live two-H tail's matching `ptr<H>`,
`Allocation`, and `LifetimeDomain`, ending the tail root and releasing
the same full backing. Definition-time checking remains independent and
conditional on **recorded, unsynthesized** root/R/D entry requirements;
all actual calls must discharge them before backend. §20.4 forbids a
hidden human-proof contract. The three mismatched type-correct callers
are invalid. This is a source/semantic *admissibility clarification*
with zero changes to core value, lifetime, backing, dependency or release
laws and zero new general owner/effect mechanism. Candidate-only until
independent Coordination ACCEPT and merge. No P implementation/native
proof is claimed.

## Draft 17.26 の主変更 — bounded two allocated H source composition

Issue #183: **exactly one completed bounded recursive nominal H** remains the only
selected type. Extend Draft17.25's one-live-allocated-H **source profile** to
**exactly two static calls to the already-selected
`try_allocate_one<H>() -> Option<OneBacking>`**, with the second call inside the
first success arm of a consuming `match`. This permits two *simultaneously live
instances* `H_h` and `H_t` of the same nominal type (not two distinct H type
registrations), in independent BackingRegions with independent LifetimeDomains.
The single-call signature, semantics, fresh allocation failure contract, and
non-Copy claims do not change. The former Draft17.24 multiple-live-root
exclusion was a deliberate **source-admission fence**, reopened only for this
finite static two-call shape; neither an unsound core invariant nor a general
permission for arbitrary repeated allocation.

Three normal paths:
- first `None`: second call not evaluated; no successful grant, domain, root or
  release, normal result `unit`;
- first `Some(head_bundle)`, second `None`: first complete typed root
  `O_h` and independent claims survive the second failure; explicitly
  `destroy`, `erase_slot`, `finalize_domain`, then matching
  `deallocate` for head **inside the second-None arm**;
- both `Some`: simultaneously live disjoint root/backing pairs
  `(O_h,R_h,D_h)` and `(O_t,R_t,D_t)`, write head link
  `None -> Some(ptr_t)`, Copy/match and safely reloan tail **only under
  stability from D_t**, unlink `Some -> None`, then two independent explicit
  root/slot/domain/backing releases. Persistent `ptr_t` is neither deref
  authority nor transfer of `Allocation_t`/Storage/domain.

The typed field ProjectionId, ordinary read/write acquisition, §10.1 provenance,
§11 mode, §13 dependency / loan scopes, §17 Change, §26 Reset, §27 finite
branch identity/availability, §3.1 distinct-live-backing invariant and §14
root lifetime transitions remain **unchanged: core semantic delta = 0**.
Unknown-as-safe, matching based on coincident local numeric IDs, pointer-based
implicit dereference, scope escape, implicit release, new allocator/effects,
generic calls, general N roots/loops, third root, detach, traversal,
external/FFI backing, C ABI/layout, modules and cJSON are not authorized.

**§4.2 old-design check:** DI-009 **KEEP** exact-size native one-H allocation
result and explicit distinct owner/slot/domain split, **INTENTIONALLY REPLACE**
only the old multiple-live-root **source Deferred fence** for this two-instance
static nesting; **DEFER** general allocator, unbounded/more roots, owner policy
and arbitrary layouts. Old experimental `NewLang_v0_surface_Draft1.md` and
`NewLang_v0_surface_Draft1_1.md` used success-only
`heap_allocate(sizeof(T), alignof(T))`, explicit grants/domain/lifetime and
matching free but did not validate two fallible nested `Option<OneBacking>`
worlds. Historical evidence is nonnormative. DI-010 **KEEP** current scoped
write-root and mode-preserving link projection; DI-007/DI-001 **KEEP** typed
`@` / `::` / reserved `.`, general ref/ptr projection **DEFER**;
DI-006 unified loan spelling **DEFER**; DI-002 future private representation
**DEFER enforcement**. No retroactive claim of complete old M9 transcript
review. Update DI-009 candidate index as PROPOSED/UNMERGED.

## Draft 17.25 の主変更 — scoped heap-resident H link ref acquisition/projection

Issue #176 は、Draft 17.24のsingle-allocated-H lifecycle sourceを前提に、
**heap-resident Hのown committed recursive linkをscope-boundに読み書きする**
二つの独立した境界をclosed source profileとして選定する。

1. **root access acquisition:** `ref_from_ptr(write,p,stable)` を
   §10.1既存の「対応するwrite accessを要求するptr→ref operation」の
   *selected bounded source spelling* として追加する。
   必ずcurrent root H incarnation、pointer provenance、BackingRegionの
   read/write access permission、range/alignment/representation、
   matching explicit `ref<read,LifetimeDomain>` stabilityとscope/dependencyを検証する。
   `ptr<H>`だけではrefもwrite authorityも作れない。
   read modeの既存`ref_from_ptr(read,p,stable)`はそのまま。
2. **root refからのexact fixed-field projection:** §17.1の既存
   statically typed projectionをclosed `r@link`へ写像し、
   `r: ref<read,H>`なら`ref<read,Option<ptr<H>>>`、
   `w: ref<write,H>`なら`ref<write,Option<ptr<H>>>`を返す。
   派生refはroot ref・stable domain ref・current root incarnationへ
   scope/dependencyが伝播し、rootより長生きしない。
   `read(r@link)`はCopyな現link semantic value packageのread、
   `replace(w@link,new_link)`は§17.4既存のordinary write/Change(L)と
   §26のOption Resetに写像する。
   **read→write access amplificationを絶対に行わない**。

`@link`はonly exactly completed §16.3 bounded recursive nominal `H`の
committed `Option<ptr<H>>` linkに限る。root refのbaseは
scope-boundのordinary `ref<read/write,H>`**lexical ref binding name**であり、
persistent `ptr<H>`、arbitrary expr、call-result、nested `@field`は対象外。
`H`の`payload:u8`もこのprofileではsource-admitしない。
`@` field、`::` sum、`.` future receiverのcategoryはそのまま。
`ref<write,H>`はordinary aliasable writeであって
exclusive/unique/noalias/end-root authorityではない。

**Core semantic delta = 0**。BackingRegion、occupancy、root placement、
governing identity、loan scope、ptr liveness、read/write≠exclusive、
fixed child incarnation、value/occurrence dependency、Change/Reset、deallocation、
§3.2 allocation failure及びlifecycleを保持する。
Production/backend/test/CI workはこの候補に含めない。

### §4.2 historical design-intent adjudication

- **DI-007 KEEP / TARGETED ADOPT CANDIDATE:** 旧non-normative
  `NewLang_v0_module_private_receiver_surface_breaktest.md`では
  `ref<read,S>@field -> ref<read,Field>`、
  `ref<write,S>@field -> ref<write,Field>`と
  `ptr<S>@field -> ptr<Field>`が分かれていた。
  旧`NewLang_v0_surface_Draft1.md`は同等のmode-preserving ref projectionを
  `r.field`/`w.field`と綴っていたが、旧breaktestとcanonical Draft17.22以降の
  punctuation adjudicationでは`@`がfield。
  今回は**ref-baseのlink-only subsetだけKEEP**する。
  ptr-base projection/dereferenceやgeneral ref-base membersは**DEFER**。
- **DI-006 DEFER:** `loan read place as r`等の統一loan候補は
  引き続きfinal syntaxの候補。`loan_read(life)`という
  existing bounded spellingをこのgateだけ再利用する。
- **DI-001 KEEP:** `@` typed projection/`::` constructor/`.` receiver予約。
  `@`のbase categoryをまず検証し、field可否の失敗による
  dotted receiver/sumなどへのfallbackを認めない。
- **DI-002 KEEP / DEFER enforcement:** 将来のdefining-module-private
  representationではfield projection/constructor/destructureのvisibilityを
  一貫させる。現v0はone visibility domainのまま。
- **DI-009 KEEP:** adopted bounded fallible allocated-H pathに全責任を保持し、
  host-seeded authority、general allocatorやABIを追加しない。
- 新設するDI-010は**PROPOSED / unmerged**のみ。
  旧M9全文はアクセス確認しておらず、非規範実験とcanonicalの権威を混同しない。

## Draft 17.24 の主変更 — single allocated recursive root lifecycle source bridge

Issue #169の**限定的**なsource/API選定である。Draft17.23で既にある
`Allocation` / `Storage` / `slot<T>` / `LifetimeDomain` /
`initialize` / `destroy` / `deallocate` / `Option` /
backing identity / root incarnation / ptr provenanceとdependency semanticsを変えない。

本revisionは、§16.3でexactly completedの**単一bounded recursive nominal `H`**について、
次の1個のlifecycleをactual sourceで組み立てるためのclosed source routeを§3.2に固定する。

```text
try_allocate_one<H>() -> Option<OneBacking>
Some(OneBacking { allocation: Allocation, raw: Storage })
    -> into_slot<H>(raw)
    -> lifetime_domain()
    -> loan_read(life) { |stable| initialize(slot, H_value, stable) }
    -> live allocated root ptr<H>
    -> lexical head@link Some(ptr) / read+match / explicit-domain safe reloan
    -> lexical head@link None
    -> loan_exclusive_read(life) { |ending| destroy(ptr, ending) }
    -> erase_slot<H>(empty_slot)
    -> finalize_domain(life)
    -> deallocate(allocation, full_raw)
```

`None`はallocation失敗で、**新規`Allocation` / `Storage` /
`LifetimeDomain`やbacking claimをcallerに公開しない**。
`Some`は同じfresh nonalias BackingRegionに対応する一個のnon-Copyかつ
non-Discardable `OneBacking` payloadを所有し、
そのwhole-value destructuringで`Allocation`とfull-range`Storage`を
正しく分離する。releaseをhost helperへ隠さない。
型`H`は`sizeof(H) >= 1`で、allocatorが作るsafe full-rangeは
**exact `sizeof(H)` / `alignof(H)`**である。
compiler-authorized layout factのみを使用し、C struct layout / target ABI /
一般`Layout<T>` sourceは不要である。

本profileは**新しいaffine claim model、general allocator / platform imports、
constructor/destructor、implicit borrowing、general generic source、
new error/effect system、C ABI、automatic cleanup**を導入しない。
追加するのは既存semantic transitionsへ写像するclosed source formsと
唯一のfailure-aware platform allocation entranceだけである。
後続P実装やNorth Star/cJSON PASSの認可・主張ではない。

### §4.2 historical design-intent gate

- **DI-008 KEEP:** raw `Storage` vs allocation authority vs typed occupancyを分離する。
  旧non-normative `NewLang_v0_surface_Draft1.md`の
  `heap_allocate(sizeof(T),alignof(T))` / `into_slot<T>` /
  `lifetime_domain` / `initialize` / `destroy` / deallocateのexplicit pathを
  保持し、`heap_allocate`の**一般source name/layout selectionはDEFER**。
  このfirst gateでは失敗の`Option<OneBacking>`とclosed exact Hを明示する。
- **DI-006 KEEP/DEFER:** 旧`loan [exclusive] read ... as ...`の
  four-mode unified syntaxは依然有力な最終候補。
  現`loan_read(local){|r|...}`を維持し、
  このwitnessに必要な`loan_exclusive_read(life){|ending|...}`を
  closed **provisional** sourceとして追加するだけで、最終loan文法を決めない。
- **DI-007 DEFER:** general `ptr@field` / `ref@field`を採用しない。
  allocated tailへのreloanは§10.1の**explicit matching domain stability**のみ、
  lexical headのexisting bounded `@` linkだけを操作する。
- **DI-002 KEEP/DEFER:** future private representation/named construct/destructure
  visibility方針は維持、moduleやaccess controlを導入しない。
- **DI-001 KEEP:** `@`はbounded field、`::`はsum constructor、
  `.`はfuture receiver用である。
- **DI-009 PROPOSED:** narrow failure-aware native allocation sourceの
  先行案と比較・non-goalsをLedgerへ記録する。historical evidenceは
  current Draftを上書きしない。旧`NewLang_M9`チャット全文を
  完全再監査できたとは主張しない。

本revisionは**core semantic delta = 0**。
`try_allocate_one<H>`以外のinfallible allocatorやfailure ABI、
additional persistent `ptr` authority、general layout・FFIを導入しない。

## Draft 17.23 の主変更 — completed recursive nominal のbounded `@link` source

Issue #157は、Draft 17.22の区切り記号と型付きfixed field意味論の上で、
§16.3の**exactly completed bounded recursive nominal**をstatic typeとする
current live direct lexical localについて、**committed recursive link fieldだけ**を
one-level `@` sourceで読み書きできるようにするtargeted clarificationである。

```newlang
let link = head@next;
loan_write(head@next) { |w|
    replace(w, Option<ptr<Node>>::Some(p))
}
```

- §17.1の`local_name@field_name` / `loan_write(local_name@field_name)`という
  **既存grammarを変更せず**、bounded eligible base-type/field profileを拡張する。
  `Pair { left:u8,right:u8 }`について既存のread/loan規則は保持する。
- 追加するbaseは§16.3でfield set/type/projectionが**exactly once completion済み**の
  一個のbounded recursive nominalのcurrent live direct lexical localだけ。
  同nominalにdeclaredされたlink field（例`next`）だけが新たにsource-admissibleであり、
  exact field typeは`Option<ptr<Self>>`。payload `u8` は完成したfixed fieldではあるが
  このsource profileでは**admitしない**。
- 読み取りはcurrent linkの`Option<ptr<Self>>` semantic value packageのordinary Copy。
  `ptr` provenance・value dependencies・conditional occurrenceに関する情報は洗浄しない。
  write loanは同じlink fixed subobjectへのordinary（non-exclusive、non-unique）
  `ref<write,Option<ptr<Self>>>`を生成し、§13.8のexactly-once / scope-nonescape /
  normal-result forwarding、§13.7のimplicit local stabilityを再利用する。
- `replace(w,new_link)`は§17.4のexisting `Change(L)`であり、新しいprimitiveではない。
  enclosing Node/root・link・disjoint payload siblingのincarnationは保持し、
  linkとancestorのcurrent factだけを更新する。§26.7に従う
  `None -> Some` / `Some -> None` / `Some(old) -> Some(new)`は
  old conditional payload occurrenceを終了し（存在する場合）、
  必要ならfresh occurrenceを開始する。old packageのreturn・surviving
  dependency checkingは§13.5a/§17.4を変更しない。
- `@`はfield routeのみ、`::`は既存§26.3 sum constructor routeのみ。
  `.`は将来のreceiver/chaining用に予約したまま。
  punctuationをcategory-selectした後にeligible lexical base/type、次にfield/variantを
  判定する。unknown/disallowed `head@payload` 等をconstructor/receiverへfallbackしない。
  **旧PR #149のmember-conditioned dotted ambiguity ruleは復活させない**。
- `loan_read(tail)` / `ptr_from_ref(r)` / `loan_read_ptr(p)` は
  §10.1–§10.2 / §13.7–§13.8の既存generic `T` semantic/source ruleを再利用する。
  production frontendの旧u8-only fenceやNode executable/backend非対応を
  新しいcanonical semantic restrictionと見なさない。
  direct aggregate-root `loan_write(node)` は引き続き追加しない。
- **core semantic delta = 0**。§16.3 completion、§17.1 Pair identity、
  §17.4 `Change`、§26 conditional occurrence、§10 ptr liveness/provenance、
  §13 hidden dependency、`Copy`/`Discardable`は全て維持する。

本revisionは**source-onlyのbounded candidate**であり、
compilerの新しいNode projection実装・recursive Checked-C/native backend、
allocation/lifecycle、cJSON、general member/ptr-base/nested field、FFI/modules、
general generic frontend等を認可しない。

### §4.2 historical design-intent check

[DI-001] Draft 17.22が採用した`@` field / `::` sum / `.` reservationを
**KEEP**する。旧Issue #148/PR #149の`head.next`案は現canonicalとは非整合であり
`head@next`へ **INTENTIONALLY REPLACE** する。旧dotted candidateの
member-filter-before-category bugを修正するのではなく、category collision自体が
現`@`/`::` grammarで存在しないことを確認する。

[DI-002] 将来のdefining-module-private representation / named construction /
destructuringの一貫したvisibility方向を **KEEP / enforcement DEFER** とし、
このrevisionのone visibility domainへ新しいpublic/private ruleを追加しない。

[DI-007] ref/ptr-base `ref@field`/`ptr@field`のgeneral sourceは **DEFER**。
`@`をimplicit dereferenceやaccess amplificationに使用しない。

[DI-003/DI-004] `Self`/explicit `self` parameter/receiver-call eligibilityは
**DEFER**。ここでの`Self`は完成したbounded recursive nominal自身を指す
**semantic type identityの略記**であり、新しいsource-visible `Self`や
module-primary type syntaxではない。receiver-like `head.next`もsource-admitしない。

旧Issue #148/PR #149のsemantic discussionはreference evidenceであり、
canonical authorityはmerge済みDraft 17.22に限る。
旧チャット`NewLang_M9`全文を読んだと仮定しない。
新しい選択がいずれも関連Ledger IDの許容したbounded profileの拡張/Deferに留まり、
unmerged candidateを`ADOPTED`としないためLedger自体は今回変更しない。
Coordination ACCEPT/merge後に必要なstatus追記を別途裁定する。

## Draft 17.22 の主変更 — bounded source punctuation separation

Issue #150 は、Draft 17.20/17.21で導入したbounded fixed-field sourceと、
Draft 17.10以来のclosed nominal sum constructor sourceの **表層構文のみ** を
次のように再裁定するtargeted source-only clarificationである。

```text
local@field                              bounded fixed-field Copy read
loan_write(local@field) { |w| ... }     bounded fixed-field ordinary write loan
SumType::Variant                        qualified payloadless sum constructor
SumType::Variant(expression)            qualified unary-payload sum constructor
```

**core semantic delta = 0**。§3.8 / §10 / §11 / §13 / §14 / §17の
place/incarnation/typed projection/ordinary ref/implicit local stability/
`Change`/`Reset`/dependency/replace、および§26のsum value/conditional occurrenceは変更しない。

- `@` はfield designatorを導入するexact one-character punctuationとする。
  これまで`local.field`をadmitしていた§17.1のPair/u8-only閉じたprofileの
  spellingを`local@field`へ置き換える。base/field/type/scope restrictionは変更しない。
  `loan_write(local@field)`も同じfixed fieldへのordinary `ref<write,u8>`を生成する。
- `::` は§26.3の**closed qualified sum constructorだけ**のための
  contextual adjacent two-`:` punctuationとする。空白を挟む`: :`は同じpunctuationではない。
  `sum_type.variant`を`sum_type::variant`へ置き換える。
  candidateはexplicit sum typeから解決し、variant/arity failure後のfallbackはない。
  このrevisionはgeneral `::` module qualification文法を追加しない。
- `.` は将来のreceiver-call/chaining方向のために **reservationのみ** とする。
  `x.f(args)` のsource admission、implicit borrow/deref、bound method、
  general member-expression systemは本revisionで導入しない。
  既存のunqualified/associated first-argument lookup semanticsは変更しない。
- field `local@field` とqualified constructor `SumType::Variant` は
  source punctuationによって**構文的に別category**となるため、
  Draft 17.20の`name.member` field-versus-sum ambiguous dotted candidate
  resolutionは本closed profileから削除する。
  field failureをconstructorへ、constructor failureをfield/memberへfallbackしない。
  同名のvalue localとsum typeがあっても、そのことだけで`@`/`::`は曖昧にならない。
- Draft 17.21のbounded recursive Nodeは型登録・completionのみを追加している。
  このrevisionはその`Node`のlink-field source read/writeを**追加しない**。
  PR #149 candidateの`node.next` / `loan_write(node.next)`は今後の
  別途審査済みsource mappingにより`node@next` / `loan_write(node@next)`として
  改訂する必要がある。Node payload等のfield source admissionも増やさない。
- §28.6のmodule/import/visibilityは引き続き **Deferred**。
  将来moduleが追加されたときの設計方向として、
  field projection / named-field construction / named destructuring /
  field pattern / interior ref/ptr projectionを**defining-module-private by default**
  とするno-foreclosure principleを記録する。
  public/transparent representation escape hatchやsum variant visibilityは別途裁定する。
  現在のone visibility domainでは既存のPair/Node sourceをvisibility errorにしない。

過去revisionの`Draft 17.20 の主変更`や`Draft 17.10 の主変更`に記載される
`.` field/constructor spellingはそのrevisionの**履歴説明**であり、
Draft 17.22のlive source ruleを意味しない。
semantic-only symbolic place pathで使用する`.field(ProjectionId)`等は
source punctuationではなく、本revisionでは変更しない。

本revisionはsource-onlyの独立candidateであり、未mergeのPR #149が
別candidate `Draft 17.22` を名乗っていても、そのbranchをauthorityとせず
現canonical Draft 17.21に直接立脚する。
どちらをmainへ先に入れるか、後続candidateのrevision番号をどう再採番するかは
independent Coordination reviewで決める。

## Draft 17.21 の主変更

Draft 17.21 は Issue #142 で裁定する lexical-root recursive topology gate の前提として、
**bounded recursive nominal identity / completion rule** と、その1ケースだけのsource mappingを追加する。

Draft 17.20までの object incarnation / ptr provenance / ref stability / fixed-subobject /
sum occurrence / dependency / `Change` / `Reset` / `replace` semanticsは変更しない。
本revisionのsemantic deltaは **declaration/type-graph constructionだけ** である。

1. **bounded nominal header identityをfield resolutionより先に成立させる**
   - one semantic compilation unit内のbounded recursive aggregate declarationは、
     field typeを解決する前にstable nominal declaration identity/headerを得てよい。
   - header identityはcompletionで別identityへ置き換わらない。
   - incompleteはcompiler semantic stateであり、source-visible C-style forward/incomplete typeではない。

2. **incomplete headerを`ptr<Header>`のdirect targetとしてだけ許す**
   - first gateでincomplete nominalを参照できるselected constructorはexactly `ptr<T>`。
   - `ptr<Header>` type formationはheaderのlayout / Copy / Discardable / field setを要求しない。
   - これはptr **type** formationだけであり、ptr value / provenance / object incarnation /
     future-incarnation reservationを生成しない。
   - `ref<Header>`、`slot<Header>`、by-value field、その他constructorを
     recursion-breakingとして本revisionで一般化しない。

3. **completionをexactly onceにする**
   - all selected field typesのresolutionとcycle validation成功後にfield setを一度だけcommitする。
   - aggregate construction / destructuring / field access / full-shape property query等はcompletion前に行えない。
   - aggregateのCopy / Discardableはcompletion後にfield typesから§4.5どおり導出する。
   - unresolved header、duplicate completion、inconsistent completionはsemantic errorで、
     failed semantic-unit registrationはpartial header/completionをpublic stateへ残さない。

4. **value-containment cycleとptr indirectionを分離する**
   - aggregate fixed fieldおよびsum payloadはvalue containmentを作る。
   - `ptr<T>` target edgeはvalue containment edgeではなく、本bounded ruleのindirection barrierである。
   - incomplete headerへ戻るpathがptr barrierを一度もcrossしない場合はunbroken by-value recursionとしてrejectする。
   - 従って `Node { next: ptr<Node> }` と `Node { next: Option<ptr<Node>> }` はcandidate admissible、
     `Node { next: Node }` はrejectする。
   - mutual recursionのsource admissionはDeferredだが、将来
     `A -> B -> A` by-value cycleをrejectし、ptr-indirected cycleをadmitできるcriterionを保持する。
   - physical C layoutはcycle admissibilityのsemantic oracleではない。

5. **whole-unit header collectionをsource orderから独立にする**
   - bounded categoryはconceptually
     `collect header -> resolve selected field types -> validate cycle -> exact completion -> value/body checking`
     の順で処理してよい。
   - physical file / textual declaration orderで結果を変えない。
   - general forward declaration syntaxやgeneral declaration-order ruleは導入しない。

6. **first experimentのoptional linkはcanonical `Option<ptr<Node>>` を使う**
   - generic Optionは§26のexisting ordinary closed-sum semanticsそのものを使う。
   - first gateではexact `Option<ptr<ThisNominal>>` type source formだけをadmitし、
     general generic-type frontend / inference / declaration grammarを追加しない。
   - dedicated `MaybeNodePtr` source sumは選択しない。
     current compilerにとってconcrete sum registrationが実装しやすいことだけを理由に、
     canonical Optionと重複するpermanent source declaration surfaceを増やさない。
   - nullable-ptr semanticsを導入しない。

7. **bounded recursive aggregate source profileを1 shapeだけ追加する**
   - exact profileは2 field:
     `link_field: Option<ptr<ThisNominal>>` と `payload_field: u8`。
   - general aggregate declaration、general generic type、mutual recursive declarations、
     methods / implicit dereference / general member chains / layout annotationは固定しない。
   - Draft 17.20のPair-only `local.field` / `loan_write(local.field)` source profileは本revisionで拡張しない。
     Node field read/write source wideningは別のtargeted taskである。

allocation / raw Storage / node-per-allocation lifecycle / recursive delete / cJSON、
general recursive type machinery、general generic frontend、FFI incomplete type、separate compilationはDeferredのままである。
本revisionはrecursive Node production implementationをauthorizationしない。

## Draft 17.20 の主変更

Draft 17.20 は Issue #128 で裁定する North Star fixed-field projection/mutation gate のための
**targeted bounded fixed-field source clarification** である。

Draft 17.19までの fixed-subobject incarnation / typed projection / ordinary ref /
dependency / `Change(P)` / `replace` semanticsは変更しない。
**semantic delta = 0** である。

本revisionは、既にcanonicalなfixed-field semanticsをactual sourceへ写像するため、
registered AVS `Pair { left: u8, right: u8 }` localに限って次のclosed profileを追加する。

1. **Copy field readをone-level local field formへ固定する**
   - `local_name.field_name` をbounded fixed-field Copy readとする。
   - baseはcurrent live ordinary lexical localで、static typeはregistered AVS `Pair`に限定する。
   - fieldはそのPairにdeclaredされた `left` / `right` のいずれかで、resultはcurrent field `u8` valueのordinary Copyである。
   - nested projection、arbitrary expression base、ptr base、generic unknown-field accessは本profileに含めない。

2. **field write capabilityはdirect field loanで取得する**
   - exact formは `loan_write(local_name.field_name) { |w| ... }`。
   - `w` は対象fixed field place/incarnationへのexactly ordinary `ref<write,u8>`。
   - aggregate rootへの広いwrite refやdedicated projection capabilityをsource上で先に作らない。
   - §13.8のexactly-once scope / nonescape / normal-result forwardingをそのまま再利用する。

3. **field-vs-sum dotted spellingをboundedに分離する**
   - simple `name.member` expressionでは、left `name` がregistered AVS Pairのordinary lexical localとして成立する
     bounded field candidateと、既存§26.3のsum-type candidateを別categoryとして解決する。
   - field categoryだけが成立する場合はbounded fixed-field route、
     sum-type categoryだけが成立する場合はexisting constructor routeを選ぶ。
   - 同じleft spellingが両categoryで成立する場合は本bounded profileではambiguity errorとし、
     新しいvalue-vs-type precedenceを導入しない。
   - category選択後のunknown field / unknown variant等を他categoryへfallbackしない。
   - frontendはsemantic resolution後にfield accessをbase binding identity + opaque ProjectionId + field typeへ固定し、
     backendへsource tokenのreparseやC offset-derived authorityを要求しない。

4. **mutationは既存structural state ruleへ直接写像する**
   - field `L` への `replace(w, new)` は既存 `Change(L)`。
   - target field incarnationとenclosing root incarnationは維持する。
   - ancestor current-value factはcompositionally refreshし、known-disjoint sibling current-value fact/incarnationは維持する。
   - surviving dependency conflictは既存§13.5a/§13.5bのoverlap ruleだけで判定する。
   - exclusive/noalias/lifetime-ending authorityや新effect categoryを追加しない。

profile外のnested/general member expression、aggregate-wide write loan、ptr field source form、
recursive nominal / ptr-valued link mutation、raw allocation/lifecycle等を本revisionだけでlanguage-invalidとは決めない。
それらは引き続き将来のtargeted source workまたはDeferredである。

## Draft 17.19 の主変更

Draft 17.19 は Issue #113 で裁定する stable-root mutation North Star gate のための
**targeted bounded ordinary write-loan source clarification** である。

Draft 17.18までの `ref<write,T>` / ptr / lifetime / dependency / `replace` semanticsは変更しない。
**semantic delta = 0** である。
本revisionは、simple current lexical local rootへordinary write capabilityを得る
North-Star-only source mappingだけを追加する。

1. **direct lexical-local `u8` write loanをbounded source formとして固定する**
   - exact formは `loan_write(local_name) { |w| ... }`。
   - `local_name` はstatic typeがcore `u8` のcurrent live ordinary lexical local rootを指す
     simple local binding nameに限定する。
   - field/subobject projection、arbitrary place expression、ptr operand、aggregate root、
     other element/type familiesは本closed profileに含めない。
   - `w` はloan body内だけで有効なfresh ordinary lexical bindingで、
     static capabilityはexactly ordinary `ref<write,u8>` である。

2. **writeをexclusiveへ強めない**
   - `loan_write` はordinary mutation authorityだけを生成する。
   - `ref<write,u8>` は既存§11.2どおりCopy / aliasableであり、
     exclusive ref、unique ownership、lifetime-ending authorityを生成しない。
   - acquisitionや後続mutationの合法性は既存のscope/dependency/effect conflict ruleへ委ねる。

3. **implicit local authorityとexactly-once scopeを再利用する**
   - current local rootのimplicit governing identityとcompiler-managed stability loanを使う。
   - programmer-visible `LifetimeDomain`、Allocation / Storage / raw backingを要求しない。
   - bodyは既存loan bodyと同じexactly-once lexical blockで、
     generated refはscope-bound / non-escapingである。

4. **Draft 17.18のnormal-result forwardingをそのまま適用する**
   - body resultとsurviving current-value stateについてscope-exit compatibilityを検査する。
   - compatibleならwrite loanを終了した後、unchanged result packageをordinary outer value flowへforwardする。
   - write loan専用result category / effect mechanismを追加しない。

5. **canonical `replace` へ直接接続する**
   - `replace(w, u8(9))` は既存§17.4のordinary `ref<write,T>` parameterへそのまま適合する。
   - successful replaceは`Change(P)`を起こしcurrent value/factを更新するが、
     root incarnation / governing relation / location identityは維持する。
   - preexisting ptr provenanceはcurrent-value identityではなくplace/incarnationを指すため、
     same root incarnationがcurrentならreplace後もそのptrはpotentially safe-reacquirableである。
   - actual lifetime endは別の`EndRoot` semanticsであり、old ptrからのsafe reacquisitionは従来どおりrejectする。

profile外の`loan_write` formを本revisionだけでlanguage-invalidとは決めない。
general/final loan syntax、write loanの他型/other-place forms、parser keyword/name policy、
field projection/mutation、raw storage等は引き続きProvisional / Deferredである。

## Draft 17.18 の主変更

Draft 17.18 は Issue #108 で裁定する local-root scalar ptr/ref North Star gate のための
**targeted loan-result / bounded source clarification** である。

Draft 17.17までの ptr/ref / LifetimeDomain / implicit local lifetime authority /
semantic dependency modelは変更しない。**semantic delta = 0** である。
本revisionは、既存意味論をactual source/value flowへ一意に写像するために、
loan normal-result forwardingとbounded local-root source profileだけを追加する。

1. **loan normal-result forwardingを固定する**
   - exactly-once loan bodyのnormal resultは、通常の `SemanticValuePackage` としてbodyから得る。
   - loan scope終了時に§13.5aのscope-exit compatibilityを検査し、ending loan scopeへ依存する
     result/current-stateがboundary後へsurviveする場合はrejectする。
   - compatibleならloan scopeを終了した後、body result packageを変更せずenclosing value flowへforwardする。
     boundaryはhidden dependencyを削除・弱化・新規推測しない。
   - 従ってscoped `ref` 自体はescapeできないが、§10.2で得たpersistent `ptr<T>` は
     ending loan scopeへのblocking dependencyを持たない限りescapeできる。

2. **ordinary receivingで十分とする**
   - forwarded loan resultはordinary expression resultと同じvalue flowへ入る。
   - `let` 等の既存receiverをそのまま使用し、loan専用receiver / result category /
     general effect systemを追加しない。
   - outer continuationによるresult useはloan scope終了後にのみ開始する。

3. **North Star用のbounded read-only source profileを固定する**
   - direct local loan: `loan_read(local_name) { |r| ... }`
   - safe ref->ptr conversion: `ptr_from_ref(r)`
   - local-derived ptr reacquisition: `loan_read_ptr(ptr_name) { |r| ... }`
   - これらはIssue #108のclosed profileだけのProvisional mappingであり、
     final/general loan syntax、write-loan spelling、field projection、raw storage APIを決定しない。

4. **local-derived ptr->refは§10.1 / §13.7をそのまま使う**
   - `loan_read_ptr` はptrだけからstabilityを推論しない。
   - compilerがptr provenanceをcurrent live lexical-local incarnationと、そのimplicit governing identityへ
     対応付けられる場合だけhidden stability loanを開始し、body内に `ref<read,T>` を生成する。
   - liveness / provenance / alignment / representation / range / read access /
     occurrence dependency等の既存§10.1 obligationをすべて満たす必要がある。
   - local incarnation終了後のreacquisitionはrejectし、生成refがliveな間のconflicting local endもrejectする。

5. **profile外をlanguage-invalidとは決めない**
   - richer operand syntax、write variant、same-spelling ordinary declarationとの一般的coexistence、
     final parser keyword policy等は本revisionでは固定しない。
   - production gateがこのclosed profileを越える必要がある場合はCoordinationへ戻す。

## Draft 17.17 の主変更

Draft 17.17 は、M9.14で閉じる exact minimal `loop` / `continue` / `break` source profile の
**targeted source/control-context revision** である。

Draft 17.16のHYBRID cyclic-state semantics、post-fixpoint relation、affine responsibility、
dependency/current-value recurrence、finite break join、zero-break semanticsは変更しない。
本revisionは、それらへexact source grammarとlexical control-target ruleを与える。

1. **exact loop expression grammarを固定する**
   - exact formは `loop '(' [loop_parameter_list] ')' lexical_block`。
   - zero parameterは `loop () { ... }`。
   - `loop { ... }` shorthandは本closed profileに含めない。
   - parameterは `parameter_name '=' expression`。
   - explicit type annotationを追加せず、initializerのnormal result static typeをparameter static typeとする。
   - parameter listのtrailing commaは許可しない。

2. **initializer order / scopeを固定する**
   - initializerはleft-to-rightに評価する。
   - 全initializerはloop parameter導入前のouter pre-loop lexical environmentでlookupする。
   - earlier parameter spellingはlater initializerへ自動的にscope導入されない。
   - 全initializerのnormal transferが成立した後、first iterationのfresh parameter bindingsを一括して導入する。

3. **continue / breakをdedicated terminating block itemとして固定する**
   - exact continueは `continue '(' [argument_list] ')' ';'`。
   - zero carried valueは `continue();`。
   - trailing commaは許可しない。
   - exact breakは `break expression ';'`。
   - bare `break;` は含めず、unit resultは `break unit;`。
   - continue / breakはordinary expression / tail expressionではない。

4. **nearest active loop targetを固定する**
   - ordinary nested lexical block / if arm / match armはcurrent loop-control targetを継承する。
   - nested loopはinner targetをnew nearest targetとしてshadowする。
   - callable block / loan body boundaryはouter loop targetを継承しない。
   - labels / multi-level break/continueは追加しない。

5. **`loop` / `continue` / `break` をordinary lexical structural-reserved setへ追加する**
   - lexer-wide dedicated keyword tokenizationは要求しない。
   - field / variant / member labelを一律予約しない。
   - malformed structural syntaxをsame-spelling ordinary name/callへfallbackしない。

## Draft 17.16 の主変更

Draft 17.16 は、M9.13で閉じる loop header の
**hybrid cyclic-state semantic contract revision** である。

Draft 17.15までのexact loop-carried transfer / scope-exit / outer non-Copy availability ruleを維持しつつ、
hidden dependency、changing semantic-package identity、outer Copy/current-value stateが
backedgeを通って再帰する場合のnormative semantic boundaryを固定する。

本revisionはexact `loop` / `continue` / `break` source grammarを固定しない。
current structural reserved setも変更しない。

1. **reference semanticsとchecker abstractionを分離する**
   - language reference semanticsは、initial entryから有限回のreachable `continue` edgeを経て到達し得るconcrete loop-header states / executionsである。
   - compilerはそれらをsoundly subsumeするabstract header state `H` を使ってよい。
   - `H` はentry stateを含み、`H`から到達し得るすべてのreachable continue successorを再び含むinductive post-fixpointでなければならない。
   - exact least-fixpoint algorithm自体はlanguage requirementではない。

2. **HYBRID state decompositionを固定する**
   - parameter count/type、per-iteration fresh binding、affine responsibility conservation、
     iteration-scope exit compatibility、captured outer non-Copy availabilityはexact invariant。
   - carried package identity abstraction、hidden dependency、outer Copy/current-value state、
     dependency-bearing current-state alternativesはcyclic abstract componentになり得る。

3. **symbolic affine packageを認める**
   - fresh iteration binding identityとdynamic semantic-package identityを同一視しない。
   - unchanged carryではsame package responsibilityをtransferしてよい。
   - transformed carryではold packageをconsumeしfresh same-type packageをnext iterationへ渡してよい。
   - abstract headerは各concrete stateでexactly one current affine responsibilityが存在することを守り、
     static type equalityだけからidentity equalityを仮定しない。

4. **continue / break / return edge classを分離する**
   - continueだけがheader recurrenceへ戻る。
   - breakはcyclic headerから導かれるfinite normal loop-exit joinへ流れる。
   - returnはloop header / break joinへ入らずenclosing function exitへ流れる。
   - iteration-local dependency escapeは各edgeでjoin前にrejectする。

5. **zero-break loopを明示的に許す**
   - statically reachable break edgeが0本でもloop自体をstatic language errorにしない。
   - normal loop outgoing edge / normal loop resultは0本。
   - bottom / never / synthetic `unit` resultを導入しない。
   - reachable return edgeは通常どおりfunction exitへ流れ、残りのexecutionはdivergeし得る。

6. **sound implementation freedomを固定する**
   - finite may-set、`Unknown`、widening、monotone finite abstract domain、inductive post-fixpoint、
     conservative analysis-precision rejectionを許す。
   - reachable dependency/stateのunder-approximation、dependency erasure、affine responsibility duplication/loss、
     first-iteration-only shortcutは禁止。
   - `Unknown` / wideningは安全性blockerを消してunsafe programをacceptする意味で使ってはならない。

## Draft 17.15 の主変更

Draft 17.15 は、M9.11で閉じる exact minimal value-producing `if` source profile の
**targeted finite-control-flow source revision** である。

Draft 17.14までの ownership / lifetime / dependency / normal-join / return semantics は変更しない。
本revisionは§27.3 / §27.4の既存finite branch/join semanticsへexact source surfaceを与え、
`if` / `else` のordinary lexical name policyを追加する。

1. **exact value-producing `if` grammarを固定する**
   - exact formは `if (expression) lexical_block else lexical_block`。
   - condition parenthesesはこのconstruct固有のdelimiterであり、general grouping expressionを導入しない。
   - conditionはexactly once評価し、static type `bool` を要求する。
   - exactly one armを評価する。
   - arm bodyは既存§19.1 lexical blockそのもの。

2. **`else`をmandatoryとする**
   - no-`else` formは本closed profileに含めない。
   - implicit false-path `unit` armやstatement-only `if` categoryを導入しない。
   - effect-only conditionalもexplicit two-arm expressionとして書く。

3. **direct `else if` sugarを固定しない**
   - exact grammarでは `else` の直後はlexical block。
   - chained conditionはelse-arm lexical blockのtailにnested `if` expressionを書く。
   - future sugarを禁止する決定ではない。

4. **`if` / `else` をcurrent structural reserved setへ追加する**
   - ordinary lexical namespaceへexact spelling `if` / `else` を導入できない。
   - lexer-wide keyword tokenizationやfield / variant / member labelのglobal reservationは要求しない。
   - malformed structural sourceをsame-spelling ordinary lookupへfallbackしない。
   - `loop` / `break` / `continue` は本revisionで予約しない。

5. **既存join / termination semanticsをそのままsourceへ接続する**
   - normal armsは§27.3 / §27.4どおりexact result type / availability / dependency / memory-state joinを行う。
   - terminating armはnormal joinへ参加しない。
   - normal outgoing edgeが0本でもbottom / never / synthetic `unit`を作らない。
   - `if`専用ownership state machineやimplicit conversionを追加しない。

## Draft 17.14 の主変更

Draft 17.14 は、R6-01 / M9.9で確認された structural source word と ordinary lexical name の
source/name-admissibility gapを局所的に閉じる
**targeted ordinary-name reservation revision** である。

Draft 17.13までの ownership / lifetime / dependency / call / return / whole-unit visibility semantics は変更しない。
本revisionは、current closed source profileの骨格を作る
`fn` / `let` / `return` / `match` と ordinary lexical namespace の関係だけを固定する。

1. **small structural setをordinary lexical namespaceから予約する**
   - current reserved structural spellingsはexactly `fn` / `let` / `return` / `match`。
   - ordinary function / parameter / local binding等、ordinary lexical namespaceへこれらのexact spellingを導入してはならない。
   - このsetはcurrent closed profileのtargeted setであり、future keyword inventoryを先取りしない。

2. **lexer-wide keyword redesignは要求しない**
   - lexerはこれらを他のwordと同じtoken classで表現してよい。
   - restrictionはordinary lexical source-name admissibilityで適用してよい。
   - parser implementationへdedicated keyword token kindを要求しない。

3. **member/nominal namespaceまで自動的に予約しない**
   - field / variant / member label等、ordinary lexical bindingを導入しない別namespaceのspellingは本revisionだけで一律禁止しない。
   - ただしmember/payload spellingをfresh ordinary local bindingへ受けるsource formでは、そのlocal binding nameに本structural setを使えない。

4. **structural source interpretationを安定化する**
   - `fn` / `let` / `return` / `match` をordinary call/nameとして温存するための
     distinguishing-shape / fallback規則は持たない。
   - current grammarでこれらがstructural introducerとして現れる位置では、そのstructural meaningを持つ。
   - malformed structural syntaxをordinary-name parseへfallbackして別programとして救済しない。

5. **`unit` は別のdistinguished-core caseとして維持する**
   - `unit` もordinary lexical namespaceへ導入できないが、理由はstructural source wordだからではない。
   - §4.9どおりcore singleton type/valueを直接表すdistinguished spellingである。
   - structural reserved setと `unit` はlexer token classを共有してよいが、semantic categoryを混同しない。

## Draft 17.13 の主変更

Draft 17.13 は、M9.8で選択した ordinary non-generic function declaration source gap を局所的に閉じる
**targeted declaration/source-name-resolution revision** である。

Draft 17.12までの ownership / lifetime / dependency / call / return / function-exit semantics は変更しない。
本revisionは、P8/P9/P10でhost registrationから与えていたordinary function identity/signature/bodyを、
sourceのtop-level declarationから与えるための最小profileだけを固定する。

1. **minimal non-generic ordinary `fn` declarationを固定する**
   - exact formは `fn name(parameters) -> ResultType lexical_block`。
   - zero parameterは `()`。
   - parameterは `name : Type`、複数parameterはcomma区切り。
   - trailing commaは本closed profileでは持たない。
   - result typeはunitを含め常にexplicitで、省略result shorthandは持たない。
   - `->` は隣接した `-` と `>` のcontextual two-character punctuatorで、`- >` は不受理。
   - bodyは既存§19.1 lexical blockそのもので、body後のsemicolonは持たない。

2. **top-level ordinary declarationとしてのみ導入する**
   - ordinary function declarationはone semantic compilation unitのtop-level ordinary declarationである。
   - lexical block itemとしてnested/local functionを導入しない。
   - general-purposeな全declaration category用 `compilation_unit := item*` grammarは本revisionでは固定しない。

3. **ordinary function signaturesをsemantic unit内でorder-independentにvisibleとする**
   - bounded ordinary function declarationsのname/signatureはbody checkingより前にsemanticにavailableである。
   - forward callはresolveする。
   - physical file / textual declaration order / host input orderでvisibilityを変えない。
   - prototype / forward-declaration syntaxを追加しない。
   - 同じordinary lexical namespace内のduplicate ordinary function nameはsignature差に関係なくerrorで、overloadを導入しない。

4. **recursionのname resolutionとanalysis precisionを分離する**
   - self / mutual recursive ordinary function namesも同じorder-independent visibilityでresolveする。
   - recursive SCCのsemantic analysisは既存§13.5cに従う。
   - compilerがそのSCCをsoundにanalysisできない場合のprecision rejectionは実装上許容し得るが、
     source-level recursion禁止ruleは本revisionでは追加しない。

5. **ordinary / associated / generic surfaceを混ぜない**
   - 本profileの `fn` はordinary lexical function declarationだけを生成する。
   - §21.7のassociated-function setへ暗黙registrationしない。
   - `fn f<T>(...)` 等のgeneric-looking declarationは本closed grammarの外。
   - generic parameter punctuation / constraints / associated-function source syntaxは固定しない。

## Draft 17.12 の主変更

Draft 17.12 は、R5-01 / M9.6で確認された `unit` source-name ambiguityを局所的に閉じる
**targeted source/name-resolution clarification revision** である。

Draft 17.11までの ownership / lifetime / dependency / explicit-return control semantics は変更しない。
本revisionは、core singleton type/valueのsource spelling `unit` と ordinary lexical name lookup / binding introduction の関係だけを固定する。

1. **`unit` をdistinguished core source spellingとして固定する**
   - type/value expression positionの `unit` はcore unit type/valueを表す。
   - `unit` はordinary lexical lookupでshadowされるpredeclared bindingではない。
   - ordinary lexical namespaceへ `unit` というnameを導入してはならない。

2. **token-level keyword redesignは行わない**
   - lexerが `unit` を一般word tokenとして表現してもよい。
   - reservationはtoken categoryではなくsource-name admissibility / resolution ruleである。
   - field label / variant label等、ordinary lexical bindingを導入しない別namespaceのspellingを本revisionだけで一律禁止しない。

3. **ordinary binding introducerは `unit` を拒否する**
   - ordinary `let` binding
   - multi-result receiver
   - aggregate destructuringが導入するfresh local binding
   - match payload binding
   - source-visible ordinary function/callable/loop parameter等、ordinary lexical bindingを導入するform
   ではexact spelling `unit` をbinding nameとして使用できない。
   source `fn` declaration grammar自体は本revisionでは固定しない。

4. **builtin identityをlexical lookupと混ぜない**
   - `unit` expressionは常にcore singleton valueを表す。
   - `unit;` expression statementやblock tail `unit` も同じcore value。
   - ordinary lexical lookup ruleは `unit` 以外について従来どおり。
   - `let unit = ...` を許可しつつ参照だけbuiltinへ吸収する到達不能binding modelは採用しない。

## Draft 17.11 の主変更

Draft 17.11 は、M9.5で選択した ordinary-function explicit-return source gap を局所的に閉じる
**targeted source-only clarification revision** である。

Draft 17.10までの ownership / lifetime / dependency / function-exit / control-flow semantics は変更しない。
本revisionは、semantic contextですでにidentity/signatureが既知の ordinary function body に対し、
既存の `return expr` semantics を§19.1のexact lexical-block sourceへ一意に写像する最小formだけを固定する。

1. **explicit returnをdedicated lexical block itemとして固定する**
   - exact formは `return expression;`。
   - `return` はordinary value expressionではなく、normal block resultを持たないterminating block item。
   - semicolonは常に必須で、semicolon無しのtail-position returnは本profileに含めない。

2. **bare returnを追加しない**
   - `return;` は本profileに含めない。
   - unit-result functionで明示的returnが必要なら、既存singleton valueを使って `return unit;` と書く。
   - C/Rust等の慣習だけを理由に別のbare-return formを増やさない。

3. **ordinary nested lexical block / match armへreturn contextを伝播する**
   - host-known / registered ordinary-function bodyをreturn-enabled rootとする。
   - そのordinary lexical descendantsはreturn-enabled contextを継承し、match arm lexical blockからもenclosing ordinary functionへreturnできる。
   - nonescaping callable blockまたはloan bodyへ入る境界では、本revisionのreturn-enabled source profileを継承しない。
     callable / loanにおけるnon-local return policyは本revisionでは固定しない。

4. **terminated edgeは既存normal join semanticsをそのまま使う**
   - return edgeは残りのblock item / tail expressionを実行せず、normal block / match / availability joinへ参加しない。
   - normal outgoing edgeが0本のconstructのためにbottom / never typeやsynthetic `unit` resultを追加しない。
   - unreachable-code warning / lint policyはnormative semanticsにしない。

5. **source ordinary-function declarationは固定しない**
   - `fn name(...)` declaration grammar、top-level item grammar、forward reference、recursion、duplicate/name-category policy、
     generic function declaration syntaxは引き続き本profileのscope外。
   - function identity/signatureはhost registration等のsemantic contextから既知でよい。

## Draft 17.10 の主変更

Draft 17.10 は、M9.1で選択した closed-sum source boundary を局所的に閉じる
**targeted source-only clarification revision** である。

Draft 17.9までの ownership / lifetime / dependency / occurrence / sum-value semantics は変更しない。
本revisionは、§26で既に定義済みのclosed nominal sum semanticsへ ordinary source を一意に写像するため、
semantic contextで既知のsum typeに対する最小constructor / match profileだけを固定する。

1. **qualified constructor source formを固定する**
   - payloadless variantは `SumType.Variant`、
     unary payload variantは `SumType.Variant(expression)` をvalid closed formとする。
   - `SumType` はsurrounding type source syntaxで既に表現可能で、semantic contextで具体的なclosed nominal sum typeへ解決されるtype formとする。
   - constructorはordinary function / associated-function / member lookupへfallbackしない。
   - unqualified variant inference、constructor overload ranking、ADL的lookupを追加しない。

2. **match arm source grammarを固定する**
   - closed formは `match expression { ... }`。
   - armは `pattern => { ... }` で、bodyは既存§19.1 lexical block。
   - arm separatorは `,`、trailing commaは許可する。
   - `=>` は隣接した `=` と `>` からなるcontextual two-character punctuatorであり、`= >` はarm separatorではない。
   - newlineは引き続きwhitespaceでありarm separatorではない。
   - empty arm listはsyntaxとして許可し、closed sumに対するlegalityは通常のexhaustiveness ruleで判定する。

3. **v0 sum patternのexact source formsを固定する**
   - `Variant`
   - `Variant(binding)`
   - `Variant(_)`
   だけを本profileで受理する。
   - variant名はscrutineeのstatic nominal sum typeだけに対して解決する。
   - standalone `_`、nested / OR / literal / range / aggregate pattern、guard、implicit ref/mut modeは追加しない。

4. **consuming / borrowed mappingをsyntaxではなく既存static type ruleへ接続する**
   - ordinary sum value scrutineeはconsuming match。
   - `ref<read,Sum>` / `ref<write,Sum>` scrutineeはborrowed match。
   - mode keyword、implicit borrow/deref、source-visible lifetime/effect annotationを追加しない。

general sum declaration grammarは引き続きProvisionalである。
本revisionはpredefined `Option<T>` / `Result<T,E>` およびsemantic contextで既知の同等closed nominal sumを対象とし、
sum declaration、general pattern system、production frontend実装を固定しない。

## Draft 17.9 の主変更

Draft 17.9 は、production compiler P5 Phase A で確認された source-surface gap を局所的に閉じる
**targeted source-surface clarification revision** である。

Draft 17.8 までの ownership / lifetime / dependency / raw-storage / aggregate-value semantics は変更しない。
本revisionは、既に定義済みの意味論を production frontend へ写像するために必要な最小 source formだけを固定する。

1. **multi-result operation の dedicated receiving form を固定する**
   - `let (a, b, ...) = expression` を、複数の独立したresult responsibilityをfresh bindingsへ受け取る専用binding formとする。
   - これはtuple value / tuple type / general tuple patternを導入しない。
   - RHSを一度だけ評価し、result countとreceiver countがexactly一致した場合だけ、全receiver bindingを一括して成立させる。
   - 途中failureで一部receiverだけを成立させない。

2. **lexical block の最小 item / tail-result source ruleを固定する**
   - newlineは従来どおりwhitespaceでありstatement terminatorではない。
   - non-tail itemは `;` で終了する。
   - 最後のsemicolon無しexpressionだけがtail resultになる。
   - tail expressionが無いblockのnormal resultは `unit`。
   - `expr;` はresultをdiscardするsource formであり、ordinary `Discardable` ruleを迂回しない。

3. **registered fixed-shape aggregate の最小 construction / whole-value destructuring formを固定する**
   - semantic contextで既知のnominal aggregateについて `Pair { a: expr_a, b: expr_b }` をaggregate value constructionのclosed formとする。
   - `let Pair { a, b } = expr` をwhole-value destructuringのclosed formとする。
   - fieldは全てexactly once指定し、partial-move state、rest pattern、nested pattern、renaming、aggregate declaration grammarは追加しない。

sum / match のexact constructor / arm surfaceは引き続きProvisionalとする。
P5は本revisionで固定するaggregate routeを使用できる。

## Draft 17.8 の主変更

Draft 17.8 は、R1 post-fix targeted revalidation で確認された `take` の access-boundary gap を閉じる
**single-issue semantic clarification revision** である。

Draft 17.7 の Storage / initialize / ptr / span / dependency semantics は維持し、次の一点だけを明文化する。

1. **ordinary-safe `take` は source current value を ordinary value-flow へ取り出すための read access を要求する**
   - explicit BackingRegion 上のrootでは、source backingがordinary read accessを許さなければならない。
   - write-only backingで `initialize` / mutation / `destroy` が可能であっても、`take` によってold `T` valueを回収してread authorityを迂回してはならない。
   - `destroy` はold valueをcallerへmaterializeしない単一transitionなので、`take + discard` という説明だけを理由にordinary read accessを要求しない。
   - target/platform固有のlifetime-end contractが追加accessを要求する場合は、そのboundary contractに従う。

## Draft 17.7 の主変更

Draft 17.7 は、独立 Red Team R1 first-pass で確認された boundary gap を局所的に閉じる
**targeted semantic closure revision** である。

Draft 17.6 の lifetime / dependency / occurrence / raw-byte model は維持し、
次の5点だけを明確化する。

1. **Storage claim は v0 では non-empty とし、split を exact partition として定義する**
   - safe `Storage` のrange lengthは常に1以上とする。
   - `split(storage,k)` は `0 < k < storage_len(storage)` を要求する。
   - resultは元rangeを欠落・重複なくexactly partitionする。
   - zero-size allocation requestのlibrary/platform surfaceはcore Storage semanticsとは分離する。

2. **typed `initialize` にdestination backing write-access obligationを追加する**
   - `slot<T>` 自体はempty occupancy claimであり得るが、ordinary-safe `initialize` は
     `T` representationを成立させるために必要なtarget-defined write accessを要求する。

3. **implicit local lifetime authorityを ptr -> ref のstability evidenceへ接続する**
   - §10.1のexplicit domain-ref formはexplicit `LifetimeDomain` の代表形とする。
   - §13.7のcompiler-managed local governing identityでは、同等のhidden stability evidenceをcompilerが供給してよい。
   - `unchecked` でもsemantic stability proof自体は省略できない。

4. **zero-length span は BackingRegion identityを要求しない**
   - length 0 のspanはobject / byte rangeをcoverせず、dummy object、sentinel pointer、
     zero-byte allocation、dummy BackingRegionを必要としない。
   - non-empty spanのsingle-live-BackingRegion ruleは維持する。

5. **R1のconservative-rejection findingsはsemantic変更にしない**
   - sum `Discardable` は引き続きtype-wide static propertyとする。
   - compilerがpermitted widening / proof-precision不足によりsafe programをrejectし得ることも維持する。

## Draft 17.6 の主変更

Draft 17.6 は Draft 17.5 を基礎に、M8.6 representative systems workload validation で発見され、
M8.3R targeted reopen で閉じた **raw Storage scalar byte bridge** を normative text へ統合する
**minor raw-storage closure revision** である。

Draft 17.5までのobject / lifetime / authority / placement / dependency / relocation semanticsは維持する。
本revisionはwire / disk / network / database page等のportable explicit codecをordinary NewLang sourceで記述するために、
既存raw representation stateと既存core `byte` scalarの間の最小bridgeだけを追加する。

1. **`byte` をordinary raw representation octet scalarとして閉じる**
   - `byte` はinteger familyとは別のsemantic scalarであり、exactly 256 valuesを持つ。
   - v0 ordinary Storage profileではone Storage byte = one 8-bit octetとする。
   - `byte` はCopy + Discardableで、arithmeticを暗黙には持たない。
   - `byte` と `u8` の間にexplicit total bijective value conversionを持つ。

2. **raw representation validityをDefined / Unspecifiedとして明文化する**
   - `Defined` はruntimeで一つのwell-defined byte valueを持つことを意味し、compilerがexact constantを知ることを意味しない。
   - fresh allocationやtyped lifetime end後のraw bytesは`Unspecified`でよい。
   - `Unspecified`をordinary-safe scalar readでsemantic `byte`へ変換してはならない。

3. **Storage-relative scalar byte observation / updateを追加する**
   - `storage_read_byte(ref<read,Storage>, usize) -> byte`
   - `storage_write_byte(ref<read,Storage>, usize, byte) -> unit`
   - 両operationはStorage claimをconsume / replace / split / mergeせず、typed lifetimeやptr provenanceを生成しない。

4. **safe readはDefinedを要求し、writeはDefinedを確立する**
   - readはbounds、ordinary raw-read access、selected byteのDefined validityをpreconditionとする。
   - writeはboundsとordinary raw-write accessをpreconditionとし、selected byteをDefined(value)へ更新する。

5. **raw-definednessはhidden semantic factとして扱う**
   - source-visible `RawRange` / `DefinedStorage` / initialization bitmap typeは追加しない。
   - compilerはrange / prefix / singleton等のsound approximationで`RawDefined` factを保持・要約してよい。
   - proofを失った場合はDefinedを仮定せず、compile-time rejectionまたはexplicit `unchecked`へ落とす。

6. **external byte-producing boundaryのextension pointを固定する**
   - future platform / I/O / FFI operationが実際にdefined external bytesを書いた場合、そのsemantic summaryは対象rangeの`RawDefined`を確立してよい。
   - これはStorage authority、typed lifetime、ValuePackage、ptr provenanceをmintしない。

7. **`copy_raw_bytes`との非対称性を明文化する**
   - raw copyは`Unspecified`を含むrepresentation stateをpointwiseに転送できる。
   - scalar readは`Unspecified`をinterpretできない。
   - scalar writeはselected byteをDefinedにする。

Draft 17.6 はpointer arithmetic、raw pointer、persistent raw range/slice、bytes-to-typed overlay、
`repr(C)` / packed struct、general transmute、typed raw multi-byte load/store、general reflection / `Layout<T>`、
FFI subsystemを追加しない。

## Draft 17.5 の主変更

Draft 17.5 は Draft 17.4 の semantic model を変更せず、§12 の exclusive reborrow と
§18.2 の ordinary non-Copy argument transfer の関係を call / primitive-operation boundary で
明文化する **normative clarification revision** である。

production compiler P3 の実装検討で、次の二つの規則だけを読むと適用順序が曖昧に見えることが確認された。

- ordinary non-Copy binding を argument に使うと consume / ownership transfer する。
- `exclusive ref` からは、より短い scope の exclusive child を reborrowでき、child終了後にparent authorityを再利用できる。

Draft 17.5 はこの関係を次のように固定する。

1. **already-selected parameter / primitive operandへのexclusive-ref argument useはreborrowする**
   - selected callee parameterまたはprimitive operandが、既存規則の下でcompatibleな `exclusive ref<...,T>` を要求し、
     actualがexisting exclusive-ref bindingである場合、そのargument useはordinary non-Copy transferではなく§12のexclusive reborrowである。
   - child exclusive refはcall / operation extent以下のfresh hidden scope identityを持つ。
   - childがliveな間、parent exclusive refのconflicting useはsuspendされる。
   - child終了後、parent bindingは再びusableになる。

2. **これはgeneral implicit borrowではない**
   - ordinary value `T` から `ref<T>` / `exclusive ref<T>` を暗黙生成しない。
   - overload ranking、user-defined conversion、general implicit conversionを追加しない。
   - exclusive-ref間の新しいauthority weakeningを追加しない。type compatibilityは既存規則で決まる。

3. **ordinary non-Copy transferは維持する**
   - `let e2 = e1` のようなordinary value transferでは、exclusive refも通常のnon-Copy valueとしてsourceをconsumeする。
   - `LifetimeDomain` / `Allocation` / `Storage` 等の他のaffine/non-Copy authority argumentは、別途reborrow ruleが規定されない限り§18.2のordinary transferに従う。

4. **`take` / `destroy` の `ending` へ適用する**
   - canonical `take(p, ending)` / `destroy(p, ending)` は、callerのouter `ending : exclusive ref<read,LifetimeDomain>` をconsumeしない。
   - operation-local exclusive childがlifetime-ending authorityを行使し、operation終了後はouter `ending` を逐次再利用できる。

このrevisionはsemantic mechanismを追加しない。
§12で既に採用済みのexclusive reborrowをfunction / primitive-operation argument useへ明示適用し、
§18.2の一般non-Copy transfer ruleとの優先関係を固定するだけである。

## Draft 17.4 の主変更

Draft 17.4 は Draft 17.3 と M7.3–M7.5 の backend / C-interop / foreign-boundary pressure test を統合した
**M7 closure / status revision** である。

Draft 17.3 の object / lifetime / placement / dependency / raw-storage semantics は変更しない。
新しい source-visible FFI、effect system、function-pointer mechanism、C-layout aggregate mechanismも追加しない。

M7 の adjudication は次の三点だけを normative text へ反映する。

1. **native aggregate と C ABI representation を明確に分離する**
   - native aggregate / sum は、foreign boundaryを越えることだけでC ABI layout identityを得ない。
   - C aggregate interoperabilityを提供する場合、native semantic valueと明示的なC compatibility representationの間を
     semantic field / variant marshallingで接続する。
   - targetごとのC calling / return classificationはcompatibility/backend layerの責務であり、
     NewLang source-level ownership / lifetime / alias semanticsを変更しない。

2. **foreign signature と semantic summary を分離する**
   - foreign function signature、calling convention identity、pointer type、aggregate parameter shapeだけから、
     semantic non-mutation、no-retain、callback behavior、ordinary-return behavior等を推論しない。
   - adequate summaryが無い場合は§13.5cの既存`Unknown` ruleへfallbackする。

3. **v0 scopeを閉じる**
   - persistent function pointer、normative basic FFI surface、general external/static-backing APIは
     v0 core/APIから **Deferred** とする。
   - experimental compiler hook / compatibility frontend / generated C shimを用いた検証は妨げない。
   - external backingのordinary-safe import obligation、foreign raw location / `ValuePackage` boundary、
     `Unknown`の非permission性はDraft 17.3までに既にnormativeであり、そのまま維持する。

LLVM `noalias` / capture attributes / `llvm.lifetime.*`、target ABI classifier、generated C shim strategy、
foreign Checked-MIR fact representation等の具体loweringはsource semanticsではなくbackend contractに属する。

Draft 17.4 はDraft 18級のsemantic revisionではなく、M7で得た反証結果を既存境界へ帰着させ、
「何を今は仕様化しないか」を確定するminor closure revisionとする。

## Draft 17.3 の主変更

Draft 17.3 は Draft 17.2 を基礎に、M6.2 / M6.3 のdynamic-container pressure testと
既存言語・runtimeの外部調査から得た **authority-preserving dynamic-region closure** を反映する
**semantic consolidation revision** である。

Draft 17.2 の object / lifetime / placement / dependency / raw-storage semantics は維持する。
本revisionの中心は、新しいcontainer primitiveを増やすことではなく、
Draft 17.2 §15 のdynamic bridgeを次の小さな一般則へ狭めることである。

```text
metadata describes occupancy
metadata does not mint or erase authority
responsibility is conserved and transferred
```

1. **dynamic container metadataとauthorityを分離する**
   - container metadataはsteady-stateのoperational occupancyを記述してよい。
   - metadataの値だけから`Storage` / `slot<T>` / live-object responsibilityを生成または消去してはならない。
   - metadataが`empty`を示すことは、それ自体ではraw Storage authorityの存在を意味しない。

2. **dynamic hidden responsibilityをrooted ownerに保存する**
   - dynamic containerは、BackingRegion/root originに結び付いたunique responsibility ownerの内部へ
     vacant/live responsibilityを封じてよい。
   - selected locationのclaimを外へ出す操作はauthority reconstructionではなく、
     ownerが既に保持するresponsibilityの一時的なtransferでなければならない。
   - claimが外にある間、owner側は同じresponsibilityを重複利用してはならない。
   - claim return / lifetime transitionではresponsibilityをexactly once ownerへ戻す、または別の明示的consumerへtransferする。

3. **whole Storageはreconstructせず、保持していたroot responsibilityを閉じて返す**
   - explicit `Storage` partitionが存在するならsafe `merge`を優先する。
   - dynamic region内部へresponsibilityを封じた場合は、全live responsibility・outstanding claim・borrow・transitionを閉じた後、
     region/root ownerをconsumeしてoriginのraw responsibilityを返してよい。
   - metadata / pointerだけを根拠に一般的なwhole-Storage authorityを再構成するprimitiveはv0 coreへ固定しない。

4. **steady-state metadataとtransition-local responsibilityを区別する**
   - lifetime transition中、一時的にpublic metadataとphysical/object stateが一致しないことは許される。
   - その間の未公開responsibilityはscoped claim / guard等が所有し、責任を失わせてはならない。
   - inconsistent public stateをsafe observer / reentrant callbackへ公開してはならない。
   - fallible stepを含む場合は、failure pathがresponsibilityを一意にrestore / returnしてからcontrolを外へ返さなければならない。

5. **compiler-provided layout knowledgeとmemory authorityを分離する**
   - opaque generic `T`についても、compilerはtarget-dependentなsize / alignment / element stride等のlayout factsを提供してよい。
   - そのknowledgeは`Allocation` / `Storage` / occupancy / provenance authorityを持たない。
   - field offset / padding map / C-compatible ABI / cross-version ABIを公開することを意味しない。
   - `Layout<T>`等の具体的source spelling、runtime materializationの有無、query APIはProvisionalとする。

6. **dynamic claim source spellingを固定しない**
   - semantic baseはroot/origin-boundなnon-duplicating responsibility transferとする。
   - linear receipt/token、nonescaping closure helper、privileged/dependent hook等の具体surfaceはlibrary/API polish対象である。
   - existing `block(...)`上でlinear claimを明示的にthreadできる場合、そのためだけにexactly-once callable kindを追加しない。

7. **zero-sized storable rootはv0 raw-storage closureの対象に広げない**
   - §23.1の`sizeof(T) >= 1` for storable typesを維持する。
   - future zero-sized storable objectを導入する場合、zero byte extentとlogical object responsibility multiplicityを分離して設計しなければならない。

Draft 17.3 はgeneral Pin / relocation trait、dynamic initialized-index-set typing、implicit object creation、
metadata-derived authority reconstruction、transparent pointer rebindingを導入しない。
本revisionはDraft 18級のsemantic redesignではなく、M6.2 / M6.3で得たauthority境界のminor closure revisionとする。


## Draft 17.2 の主変更

Draft 17.2 は Surface Draft 1.1、identity-validation、および numeric-closure break test の結果を反映した
**normative API-surface semantic closure revision** である。

Draft 17.1 の object / lifetime / occupancy / dependency / backing semantics は維持し、
実際のsystems workloadをsource surfaceへ写像したときに不足した小さなoperationと、
既存numeric / authority ruleのsurface-visible closureだけを追加する。

1. **`Storage` start address observationを追加する**
   - `storage_addr(ref<read,Storage>) -> addr` を ordinary-safe total observation とする。
   - `addr` はauthority / provenance / BackingRegion identityではない。
   - address equalityだけからStorage mergeability、Allocation matching、ptr provenance等を導かない。

2. **`Array<T,N>` whole-value consuming decompositionを追加する**
   - `consume_array(Array<T,N>, block(T)->unit)` 相当operationで、
     received Array valueをindex順に各element valueへexactly-once decompositionできる。
   - source-visible partially-moved Array stateは導入しない。
   - `N == 0` ではconsumer invocationは0回。
   - ordinary argument value-use ruleは維持し、Copy Array argumentを強制moveしない。

3. **ordinary write capabilityからread capabilityへのauthority weakeningをsource ruleとして明文化する**
   - `ref<write,T> -> ref<read,T>`
   - `span<write,T> -> span<read,T>`
   - candidate lookup/ranking用のgeneral implicit conversionにはしない。
   - `exclusive ref` は既存reborrow ruleを使用し、このCopy-capability weakeningには含めない。

4. **`usize` と `uintptr` のnumeric roleを分離して閉じる**
   - `usize` は size / length / count / index / byte offset / alignmentを表すtarget-sized non-negative quantity scalar。
   - `uintptr` はauthority-free numeric machine-address coordinate。
   - `uintptr` をgeneral-purpose unsigned integerとはせず、
     v0では point/displacementとして意味のある小さなmixed algebraだけを持つ。
   - `uintptr + uintptr` 等のsemantically suspicious operationをcoreへ導入しない。

5. **ordinary-safe backingに対するnumeric address coherenceを明文化する**
   - Storage byte displacementとnumeric address coordinateの対応。
   - `alignof` / allocator alignmentと`uintptr % usize`の対応。
   - このcoherenceを提供できないspecial backing / address modelはtarget/platform extension側で扱う。

Draft 17.2 は Pin / pointer arithmetic / general RawRange / trait / effect system / partial-move aggregate 等を導入しない。
本revisionはDraft 18級のsemantic redesignではなく、API polishから得たminor closure revisionとする。


## Draft 17.1 の主変更

Draft 17.1 は、Draft 17 の semantic-core closure 後に行った二本のDeep Research
（FFI / function pointer / external backing、および in-place initialization / out-pointer / field projection）と、
それらを統合したcompiler boundary experimentの結果を反映する **closure clarification** である。

Draft 17 のobject / value / occupancy / dependency semanticsを変更せず、将来のforeign / platform extensionが
既存のsafe coreを暗黙に破らないための境界だけを明文化する。

1. **external backing importのordinary-safe proof obligationを明文化する**
   - external / platform backingをordinary-safe `BackingRegion`として公開してよいのは、公開期間について
     §3.1のnon-alias invariant、backing liveness、range / alignment / access propertyをboundary側が保証できる場合だけである。
   - shared mapping / virtual alias / MMIO / DMA等でその保証を与えられないviewは、aliasするindependent safe `BackingRegion`として公開しない。

2. **pre-lifetime raw locationと`ptr<T>`を明確に分離する**
   - FFI / platform / localized `unchecked` boundaryがobject lifetime開始前のraw location tokenを扱うことは、
     future `T` incarnationを指すsafe `ptr<T>`の予約を意味しない。
   - raw location token自体からsafe `ref<T>`をmaterializeしてはならない。

3. **future privileged / foreign lifetime-start extension pointを予約する**
   - ordinary safe v0 coreのlifetime-start operationは引き続き`initialize(slot<T>, value, domain)`である。
   - ただし将来、FFI / platform / localized `unchecked` transitionが、destinationにcomplete valid representationと
     complete semantic `ValuePackage`が成立したことを別途保証したうえで、`initialize`と同じfresh-root postconditionを
     確立することを妨げない。
   - これはDraft 17.1で新しいsource-visible primitiveを追加するものではない。

4. **foreign bytesとsemantic `ValuePackage`を同一視しない**
   - raw bytesがvalid representationを形成しても、それだけで`Allocation` / `Storage` / `LifetimeDomain` identity、
     ptr provenance、hidden dependency等のvalue-owned semanticsを生成しない。
   - foreign constructionがtyped NewLang rootを開始するfuture extensionでは、それらをboundary contract / wrapperが
     明示的に成立させなければならない。

5. **`Unknown`はescape / retention / asynchronous useへのpermissionではない**
   - summary無しFFI / indirect callを`Unknown`として扱う既存ruleは維持する。
   - `Unknown`はscope-bound capabilityやraw out-locationのretention、callbackのcall-return後 invocation、
     foreign unwind / non-local transfer等を暗黙に許可しない。これらには別のexplicit foreign-boundary contractが必要である。

safe field-by-field aggregate construction、safe future-incarnation `ptr<T>`、general multi-view backing、
escaping closure / asynchronous callback semantics、general source-visible effect systemは引き続きDeferredである。

Draft 17.1 はsemantic mechanism revisionではないため、Draft 18ではなくminor closure revisionとする。


## Draft 17 の主変更

Draft 17 は Draft 16 の semantic-core closure candidate を API polish 前に再確認し、
新しい mechanism を追加せずに残っていた **root governing relation / pre-lifetime ptr / partial-construction wording** の境界を閉じる。

Draft 16 の placement / BackingRegion / aggregate construction / relocation の判断は維持する。

Draft 17 の変更は次の通り。

1. **root governing `LifetimeDomain` relation を place/state-owned state として明文化する**
   - root が `DomainId D` に governed される relation 自体は semantic `ValuePackage` の一部ではない。
   - `take` / ordinary consume-out で source governing relation は value と一緒に transfer されない。
   - fresh root の governing relation はその lifetime-start operation が与える domain から作る。
   - opaque distinct relocation だけは relocation semantics の特則として source と同じ `D` へ fresh governing relation を張る。
   - value 自体に含まれる `LifetimeDomain` identity/authority value の transfer とは別である。

2. **safe pre-lifetime `ptr<T>` minting を v0 core に導入しない**
   - safe `Storage` / `slot<T>` / `addr` から、まだ存在しない future object incarnation 用の `ptr<T>` を作る primitive は持たない。
   - safe root lifetime start では `initialize` が fresh incarnation を開始し、その結果として最初の `ptr<T>` を返す。
   - safe に得た `ptr<T>` が non-live になり得るのは、その origin incarnation/backing が後で終了して stale/dangling になった場合である。
   - platform / FFI / localized `unchecked` boundary が raw location token を導入することは別途許し得るが、future incarnation reservation semantics を safe core に持ち込まない。

3. **Draft 15 由来の stale partial-initialization wording を整理する**
   - ordinary aggregate construction は partially-live target aggregate state を持たない。
   - core が追跡する explicit partial occupancy は `Storage` / `slot` に限定し、dynamic containerは§15のrooted responsibility bridgeで扱う。
   - safe field-by-field aggregate construction は Draft 16 と同じく Deferred のままとする。

Draft 17 でも:

- pre-lifetime/future-incarnation pointer reservation
- construction typestate / commit protocol
- Pin / Unpin
- Relocatable / general relocation trait
- source-visible lifetime/effect system
- general multi-view physical-alias model

は追加しない。

Draft 17 の目的は、API spelling を決め始める前に **何が value とともに移り、何が root state に残るか** と
**ptr provenance がいつ発生するか** を明確にすることだけである。

---

## Draft 16 の主変更

Draft 16 は Draft 15 全体を横断して破壊レビューし、
§3 BackingRegion / occupancy、§13 semantic value package、§14 lifetime transition、
§16–17 aggregate construction、§24 opaque relocation の間に残っていた
**placement / backing identity / construction semantics の境界**を閉じる。

Draft 15 で確定した:

```text
typed semantic move      = take + initialize
raw byte transfer        = Storage-authorized overlap-safe transfer
opaque object relocation = localized runtime boundary
```

という三分割、および:

- `ref<read,Storage>` は ordinary place capability
- opaque relocation は source governing `LifetimeDomain` identity を保存
- raw/object occupancy responsibility を conservation する
- same-place は BackingRegion identity + exact range の semantic no-op
- unspecified raw representation state は raw copy 可能
- ordinary raw transferにはBackingRegion access propertyが必要
- distinct relocationはfresh destination provenanceへの入口を作る

という Draft 15 の判断は維持する。

Draft 16 の変更は次の通り。

1. **object/root placement backing relation を place/state-owned state として明文化する**
   - live lifetime root は `(BackingRegion identity, occupied byte range)` からなる placement relation を持つ。
   - placement relation は semantic `ValuePackage` の一部ではない。
   - `take` / consume-out / relocation でsource placementはvalueと一緒にtransferされない。
   - `initialize` / consume-out destination / relocation destination はdestination側の backing/range からfresh placement relationを得る。
   - value内部の `Storage` claim、`Allocation` authority、ptr provenance、hidden backing dependency等は従来どおりvalue-owned stateとしてtransferする。

2. **distinct live BackingRegion identity の ordinary-safe non-alias invariant を追加する**
   - ordinary safe native semanticsでは、異なるlive BackingRegion identitiesは同じabstract backing byte instanceを同時に共有しない。
   - machine address equality / inequalityとは別のabstract-machine invariantである。
   - virtual alias / shared mapping / FFI等のspecial backingはplatform-specific / localized `unchecked` boundaryで扱い、aliasする二つのordinary independent BackingRegionとしてsafe coreへ公開しない。
   - multiple-view backing model自体はv0ではDeferred。

3. **safe field-by-field aggregate construction を v0 core からDeferredへ移す**
   - `slot<Pair>` からfield `slot<A>`をloanして`initialize`する一般mechanismをv0 coreに持たない。
   - ordinary aggregateはsemantic valueとして構築し、whole `slot<Pair>` へ一度に`initialize`する。
   - compiler/backendはobservable partial object stateを作らない限りin-place constructionへ最適化してよい。
   - dynamic-index partial initializationは従来どおりcontainer metadata + localized dynamic-container bridgeで扱う。ただしDraft 17.3では、このbridgeをmetadata-derived authority reconstructionではなく§15のrooted responsibility transferに限定する。

4. **`into_slot<T>` のrange sizeをexactにする**
   - input `Storage` range lengthは `sizeof(T)` とexactly equalでなければならない。
   - larger raw rangeは`split`でexact-size fragmentを作ってから`into_slot<T>`する。

5. **opaque relocation の structural freshness を明文化する**
   - distinct relocationではplace-owned structural stateをtransferしない。
   - source root placement / root incarnation / fixed-subobject incarnations / current-value facts / conditional occurrence identitiesはsource側で終了する。
   - destination側にfresh root placement、fresh root/fixed-subobject incarnations、fresh current-value facts、必要なfresh conditional occurrencesをordinary structural semanticsに従って作る。
   - exactly-once transferするのはsemantic value packageである。

Draft 16 でも:

- persistent `RawRange` / `RawSpan`
- Pin / Unpin
- Relocatable / TriviallyMovable
- general relocation trait
- general cleanup effect system
- source-visible lifetime parameter
- general multi-view physical-alias model
- safe in-place partial aggregate construction protocol

は追加しない。

Draft 16 の目的は新しいpolicyを導入することではなく、
**place-owned physical placement と transferable semantic value を最後まで分離し、
既存の小さいmechanism setを閉じること**である。

API spelling は引き続き provisional とする。

---

