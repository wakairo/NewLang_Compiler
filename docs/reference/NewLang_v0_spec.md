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

The proposed source addition is [§3.2b.8](#32b8-one-cached-tail-read-while-detached-original-c-remains-live). If Draft17.39 is reviewed and selected by protected `main` CURRENT_SPEC, the previously selected Draft17.38 rules carry forward unchanged. The revision notes below retain their original selection history.

## Draft 17.38 の主変更（C832 / Issue #1407 — CURRENT_SPEC選択時の限定SOURCE採用）

**Authority and adoption fence:** Anchored adopted Compiler/main `6e351e76ee8ef03cb77717375431462166e3b21a` / `CURRENT_SPEC`→Draft17.37. [M1405 Gates A–C / C827 FINAL](https://github.com/wakairo/NewLang_Compiler/issues/1405#issuecomment-6854203411) and [Coordination C831 docs-candidate release](https://github.com/wakairo/NewLang_Compiler/issues/1405#issuecomment-6868259551) authorize exactly a *candidate* contextual source spelling, **not** a new memory law or an adopted compiler facility. This Draft is normative **only if** independently reviewed and selected by protected `main` `CURRENT_SPEC`; an unmerged PR branch's own selector is not adoption.

**The one source-eligibility addition:** [§8.2](#82-unchecked), [§10.1](#101-ptr---ref) and [§21.8](#218-ordinary--future-qualified-lookup) clarify a single operation-local explicit H read-ref form:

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
[§3.2b.6 below](#32b6-draft-1736-c748--exact-all-live-last-c-unlink-by-three-further-changes)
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

## 0. 文書の読み方

この仕様書では、項目を次の状態で扱う。

- **Fix**: v0 の意味論として採用する。
- **Provisional**: v0 実装で試すが、実装経験により変更してよい。
- **Deferred**: v0 の対象外。将来仕様で検討する。
- **Open**: v0 コンパイラの実装前または実装中に詰める必要がある。

コード例は原則として概念記法であり、最終構文を固定しない。

---

# 1. 言語の目的

## 1.1 主対象

NewLang は、C が現在担っている低水準システムプログラミング領域を主対象とする。

- OS / kernel
- embedded / bare metal
- allocator / runtime / GC
- database internals
- game engine
- custom container
- intrusive data structure
- memory reclamation
- low-level library
- C で書かれている既存コードの段階的移行

一般アプリケーション開発のすべてを一つの言語で置き換えることは目的としない。

## 1.2 設計原則

NewLang v0 の中心原則は次である。

> **Policy-neutral, mechanism-strict.**

言語は、特定のメモリ管理方式・所有権設計・コンテナ構造を一律に強制しない。
一方で、局所的かつ機械的に確認可能な事実はコンパイラが厳格に検査する。

別の表現では、

> C を選びたくなる状況で、データ構造とアルゴリズムそのものについて直接考えられ、
> C より事故が少なく、Rust 固有の ownership / borrow の認知負荷を必要以上に持ち込まないこと。

を狙う。

## 1.3 v0 で重視するもの

- 意味論の小ささ
- 直交性
- 低水準制御
- 明示性
- unsafe / unchecked 責任の局所化
- コンパイラで検査できるものは検査する
- 実装して壊せること
- 後から機能追加できる余白を残すこと

## 1.4 v0 で重視しないもの

- 構文糖の豊富さ
- 高度な型推論
- すべての抽象化を言語本体で表現すること
- 既存言語の便利機能の網羅
- 安定 ABI の早期固定
- 高度な最適化
- 完全なソース互換性

---

# 2. v0 の非目標

以下は v0 では原則として導入しない。

- traits / interfaces / type classes
- associated output types
- specialization
- higher-kinded types
- subtyping
- variance system
- existential types
- escaping closures
- async / await
- exceptions / panic
- RAII / user-defined destructor
- automatic scope cleanup
- general effect system
- multi-dispatch
- function overload ranking
- dependent result type inference
- concurrency / atomics
- volatile / MMIO の本格仕様
- packed struct
- `repr(C)` 相当
- explicit field offsets
- general representation transmute
- general pointer arithmetic
- nullable pointer as primitive
- arbitrary integer-width literal arithmetic beyond v0 needs
- Pin / Unpin 型system
- relocation trait / destructive-move trait
- automatic repair of self/interior pointers during move or replace

---

# 3. Abstract Machine の基本概念

## 3.1 BackingRegion

**Provisional**

`BackingRegion` は、ある byte range の backing bytes 自体が現在存在することを表す
abstract-machine identity である。

BackingRegion は少なくとも概念的に:

- fresh identity
- byte range / size
- required alignment information
- target-defined access properties

を持つ。

BackingRegion identity は machine address と同一ではない。
同じ address range が後に再確保されても、別 BackingRegion incarnation として扱える。

### ordinary-safe BackingRegion non-alias invariant

ordinary safe NewLang native semanticsでは、異なる二つの **live** `BackingRegion` identityが
同じ abstract backing byte instance を同時に共有してはならない。

conceptually:

```text
R1 live
R2 live
R1 != R2
    => AbstractBackingBytes(R1) ∩ AbstractBackingBytes(R2) = empty
```

このinvariantはnumeric machine addressの比較規則ではない。
address reuse、address-space差、target-specific address representation等により、
machine address値だけからBackingRegion identityまたはalias関係を決めてはならない。

OSのvirtual alias、shared mapping、device/platform mapping、FFIから導入された外部alias等、
同じunderlying bytesを複数viewから同時に観測する必要があるmemoryは、
ordinary safe coreでaliasする複数のindependent BackingRegionとしてmintしてはならない。

そのようなmemoryは:

- target/platform-specific backing operation
- FFI / compatibility layer
- localized `unchecked` boundary
- 将来のsingle backing identity + multiple view model

等で扱う。

v0はgeneral multi-view backing modelを定義しない。
platform boundaryがこのinvariant外のaliasを内部で扱う場合も、
そのaliasをordinary safe `Storage` / `slot<T>` / live-object claimの重複として外部へ公開してはならない。

### external / platform backing import obligation

external / platform backingをordinary-safe `BackingRegion`としてsafe coreへ公開するboundaryは、
その公開期間について少なくとも:

- backing bytesが必要なextentでliveである
- 公開するrange / alignment / target-defined access propertyが正しい
- 同じabstract backing bytesをaliasする別のordinary-safe live `BackingRegion`を同時に公開しない

ことを保証しなければならない。

この保証を与えられないshared mapping / virtual alias / device / DMA / foreign viewは、
ordinary-safe independent `BackingRegion`へpromotionしてはならない。
そのviewはplatform / FFI / localized `unchecked` boundary内部に留めるか、
将来のsingle-backing + multiple-view extensionで扱う。

このimport obligationはnumeric address equalityからBackingRegion identityを推論する規則ではない。
同じmachine address / physical pageを観測したという理由だけで同じ`BackingRegion` identityを自動的に再利用してはならない。

この規則によりordinary safe stateでは、distinct BackingRegion identityを
occupancy / relocation / alias analysis上のnon-alias根拠として用いてよい。

BackingRegion identity を per-object runtime tag としてmaterializeすることは要求しない。
compiler / semantic IR が必要な範囲で保持してよい。

BackingRegion は次のいずれかで管理され得る。

- explicit dynamic allocation
- compiler-managed lexical backing
- static / externally provided backing
- C / platform compatibility boundaryから導入されたbacking

本節はallocation policyを一律に定めない。

## 3.2 Allocation authority

explicit に最終 deallocation 可能な BackingRegion に対し、
conceptual `Allocation` authority を一つ対応させる。

性質:

- non-Copy
- non-Discardable
- backing region identity を保持する
- backing bytes を最終的に deallocate する authority
- occupancy claim ではない
- object lifetime-ending authority ではない
- alias exclusivity authority ではない
- dereference authority ではない

> **Backing lifetime authority != object lifetime authority.**

`Allocation` のvalue自体はtransfer可能である。

```text
let a2 = a1
```

のようなnon-Copy transferではauthority valueの保存場所だけが変わり、
対応する BackingRegion identity と既存の `Storage` / `slot` / live objectとの関係は維持される。

`Allocation` の concrete allocator handle / pointer / size 等のruntime representationは
allocator / platform APIに依存してよい。
本仕様が要求するのはsemantic authorityであり、
追加のper-subobject runtime metadataではない。

### conceptual allocate

native allocator surface は後で決めるが、semanticには:

```text
allocate(size, align)
    -> (Allocation, Storage)
```

相当の成功結果を想定する。

返される `Storage` は新しい BackingRegion のfull rangeをcoverするraw claimである。

v0のsafe `Storage` claimは§3.3によりnon-emptyである。
従ってこのconceptual success transitionが`Storage`を返す場合、requested / resulting range sizeは1以上でなければならない。
zero-size allocation requestをlibrary / allocator APIがどのように表現・short-circuit・失敗扱いするかは
そのsurfaceの責務であり、zero-length `Storage`をmintして解決してはならない。

allocation failureの `Result` 等のsurfaceはsum type設計後に決める。

### conceptual deallocate

```text
deallocate(
    allocation: Allocation,
    storage: Storage
) -> unit
```

は少なくとも:

- `allocation` と `storage` が同じ BackingRegion identity に属する
- `storage` がその BackingRegion の full range をcoverする
- required allocator / platform preconditions が成立する

ことを要求する。

`deallocate` は両authorityをconsumeし、その BackingRegion lifetimeを終了する。

`Allocation` 単独ではdeallocateできない。

full-range raw `Storage` が必要であるため、
safe pathではそのrangeとoverlapする:

- live lifetime root
- `slot<T>`
- other `Storage`

のoccupancy claimは残っていない。

dangling可能な `ptr<T>` は残っていてよい。
deallocation後、それらはdead BackingRegionを指すpersistent tokenとなり、
safe ref生成には使えない。

### Draft 17.24 bounded allocated recursive root source profile

**Applicability:** one semantic compilation unit内で§16.3どおり
exactly once completedしたone bounded recursive nominal `H`だけを対象とする
**closed and provisional** actual-source mappingである。
`H`は`Option<ptr<H>>` recursive linkと`u8` siblingを持ち、
§16.3.5により`Discardable(H) == true`。
このprofileでgeneral arbitrary `T` や別のnominalへsource admissionを拡張しない。
type argument `H` はコンパイル時に明確にresolveされたこの一個のnominalのみであり、
generic function/declaration grammarを一般化しない。

#### Closed built-in source forms

```text
one_allocation
    := 'try_allocate_one' '<' H '>' '(' ')'

allocation_result_type
    := 'Option' '<' 'OneBacking' '>'

one_backing_whole_destructure
    := 'let' 'OneBacking' '{' 'allocation' ',' 'raw' '}' '=' expression ';'

one_into_slot
    := 'into_slot' '<' H '>' '(' storage_name ')'

one_erase_slot
    := 'erase_slot' '<' H '>' '(' slot_name ')'

new_domain
    := 'lifetime_domain' '(' ')'

domain_finalization
    := 'finalize_domain' '(' domain_name ')'

explicit_domain_read_reloan
    := 'ref_from_ptr' '(' 'read' ',' ptr_name ',' stable_ref_name ')'

domain_ending_loan
    := 'loan_exclusive_read' '(' domain_name ')' loan_body

one_deallocate
    := 'deallocate' '(' allocation_name ',' storage_name ')'
```

上記`H`、`OneBacking`、`read`はこのclosed builtin routeの
resolved type/contextual spellingであり、ordinary generic instantiationや
任意のmember/function namespace fallbackではない。
`initialize(slot, value, stable)`と`destroy(ptr, ending)`も
**既存§14.1/§14.3の同じsemantic primitiveを呼び出す**
本profileに限るclosed call mappingとする。
`loan_read(life){|stable|...}`は§13.8の既存direct-local read loan、
`loan_write(head@link)`は§17.1の既存bounded field write loanである。

`OneBacking`はこのselected `H`に対してcompilerが登録する
**固定二field nominal result package**であり、
`{allocation: Allocation, raw: Storage}`をexactly once保持する。
`OneBacking`自体はnon-Copy / non-Discardableである。
`Option<OneBacking>`は§26のexisting concrete closed sum
(`None` / `Some(OneBacking)`)であり、§26.12のby-value matchを使える。
payloadを`Some(_)`で捨てることは§26.13のDiscardable ruleでrejectする。
`OneBacking`はcallerへ返された実在のclaim pairをordinary
whole-value destructuringで取り出すための包みであり、
未提供の`(Allocation,Storage)` tuple source/ABIを導入しない。
compiler / allocatorがこれ以外のauthorityを内包して
callerからcleanupを隠してはならない。

`try_allocate_one<H>()`は成功時に:
1. safe native platform allocationによりfresh live BackingRegion identity `R`を
   ちょうど一つ生成し、§3.1のdistinct live non-alias contractを守る。
2. compiler-authorized target`sizeof(H)`（≥1）/ `alignof(H)`に対して
   safe readable/writableな**logical full-range**を確保する。
   allocator-private capacity/header/roundingは公開BackingRegion rangeに含めず、
   deallocation contractと一致するhandleを`Allocation`として保持する。
3. 唯一の`Allocation(R)`とfull-range nonempty `Storage(R)`を
   `Some(OneBacking)`へmove-inする。この時点ではtyped `H` rootは存在しない。
4. failなら`None`のみを返し、caller-visibleなlive`R`やnon-Discardable claimを
   mint/retainしない。allocator内で失敗前に取得したplatform resourcesがあれば
   builtin boundaryが**return前に自ら回収**し、callerへsuccess authorityを
   隠して作ったことにはしない。recoverable allocation failureをtrap扱いしない。

このplatform allocation boundaryは**記述した一つのnative allocation primitive
だけ**をcompiler/targetが実装するものであり、C `malloc` FFI、host-seeded
`Allocation`/`Storage`、untracked `unchecked` owner、GC
または一般source allocator policyを許可しない。

`into_slot<H>(raw)`は§3.4の**exact range length = sizeof(H)**とalignment,
backing liveness, raw occupancyを再検査して`slot<H>`へtransferする。
この成功profileでは上記allocation resultからstraight-lineで渡す場合、
その条件は既知である。oversized Storageの暗黙切捨て、empty claim、
remainder破棄、`slot`とoverlapする raw claimは許可しない。
`erase_slot<H>(empty)`はtyped lifetime終了後にだけ§3.4どおり
同じBackingRegion/full-rangeの`Storage`を返す。

`lifetime_domain()`は§13のfresh `LifetimeDomain` authorityを返し、
`finalize_domain(life)`は同じnon-Copy authorityをconsumeする。
finalizationは§13.8/§14に従い、governed live rootおよびdomain-dependent
live refが無い場合だけ成立する。
`loan_exclusive_read(life){|ending|body}`は
lexical local`life`に対するfresh **exclusive `ref<read,LifetimeDomain>`**
をexactly-once lexical body内だけで生成する。
live ordinary refや同domain dependent refがある間はexclusive loan取得をrejectする。
これは§13.4/§12.1の既存lifetime-ending authorityであり、
ordinary `ref<write,T>`をexclusiveへ強めるものではない。
`loan_body`は§13.8の既存body/normal-result-forwarding/nonescapeを再利用。
**最終的なloan syntax（旧`loan exclusive read ... as`を含む）は引き続きProvisional。**

`ref_from_ptr(read,p,stable)`は§10.1のread-capability
safe ptr→refそのものを、このclosed caseでspelling選定しただけである。
明示`stable: ref<read,LifetimeDomain>`がrootのgoverning identityと一致し、
ptrがcurrent live `H` root incarnationを指すこと、read permission,
alignment, representation, occurrence/dependencies等を証明できる場合だけ
ordinary `ref<read,H>`をloan-scope内で生成する。
`loan_read_ptr(p)`は**local-derived ptr profile**であって
allocated `H`について安易に流用しない。
implicit deref / unproved `unchecked ref_from_ptr(p)` / persistent ref
を新設しない。

`destroy(p,ending)`は§14.3に従い、対象`H`rootのcurrent lifetimeと
**same governing domain**のexclusive ending authorityを要求する。
successはrootのplacement/current incarnationをEndRootし
exact empty `slot<H>`を返す。`Discardable(H)`は§16.3.5により成立する。
同時にliveなconflicting refやsurviving Value/Occurrence/backing
dependencyがあればrejectする。non-Discardable ownerを捨ててのcleanupは不可。
`finalize_domain(life)`はこのafter-destroy stateでだけ許され、
戻ったslot/Storageはdomain authorityそのものを含まない。
`deallocate(allocation,raw)`は§3.2に従いsame`R`,
**full-range**かつ他のlive occupancy無しを証明して両非Copy責任を
exactly once consumeする。ptr tokenはdanglingとして残り得るが、
safe reloanは失敗する。

#### Actual-source schematic success/failure witness

```newlang
struct Node {
    next: Option<ptr<Node>>,
    payload: u8,
}

match try_allocate_one<Node>() {
    None => {
        unit
    },
    Some(bundle) => {
        let OneBacking { allocation, raw } = bundle;
        let empty = into_slot<Node>(raw);
        let life = lifetime_domain();
        let tail = loan_read(life) { |stable|
            initialize(
                empty,
                Node { next: Option<ptr<Node>>::None, payload: u8(2) },
                stable
            )
        };

        let head = Node {
            next: Option<ptr<Node>>::None,
            payload: u8(1)
        };

        let old_none = loan_write(head@next) { |w|
            replace(w, Option<ptr<Node>>::Some(tail))
        };

        let observed = head@next;
        match observed {
            None => { unit },
            Some(q) => {
                loan_read(life) { |stable|
                    let access = ref_from_ptr(read, q, stable);
                    unit
                }
            },
        };

        let old_some = loan_write(head@next) { |w|
            replace(w, Option<ptr<Node>>::None)
        };

        let empty_again = loan_exclusive_read(life) { |ending|
            destroy(tail, ending)
        };
        let full_raw = erase_slot<Node>(empty_again);
        finalize_domain(life);
        deallocate(allocation, full_raw);
        unit
    },
}
```

**This is a candidate source contract, not evidence that the current production
frontend/backend executes the witness.** The exact `H` may be renamed with
its committed link/payload field labels without changing the semantic rule;
the example's `Node` / `next` / `payload` are not privileged spellings.

- `None` branch creates no user-owned authority, ends with`unit`.
- `Some` is a non-Copy/non-Discardable aggregate obligation.
  Its field whole-destructuring moves **both** claims.
  No early return/branch exit may abandon either, the domain, or slot.
- All operations after `Some` in the closed witness are safe deterministic
  checked transitions with known preconditions; only allocation can fail
  recoverably in this first gate. Later independently fallible initialization
  or custom allocator/retry is **not** admitted.
- `old_none`, `old_some` and copied `Option<ptr<H>>` may contain
  persistent ptr tokens, but these are Copy/Discardable and do not themselves
  prolong tail root lifetime. Unlink makes head link`None` before `EndRoot`.
  Conditional`Some` occurrence Reset remains governed by §26.
- The order destroy → erase_slot → finalize_domain → matching deallocate
  leaves no live typed occupancy/slot/Storage/Allocation/domain responsibility.
  Same-address fresh reuse never makes an old`ptr<H>` current.

#### Falsifiable later-P obligations (NOT authorized here)

Positive native observer must record a real target/native allocator event
(not lexical substitution), actual typed H occupying that allocated region,
the same H address stored as the lexical head link and safely reloaned
**before EndRoot**, actual unlink, root lifetime end,
exactly one same-backing matching deallocation, and no observer cleanup.
This source/checked artifact must be the authority for native behavior,
not source-text parse, C policy or host-seeded tokens.

Required negative/control matrix, with checker rejection where the selected
source profile can express the case:

| Input/control | Required evidence |
| --- | --- |
| `None` on failing allocation | branch consumes no responsibility; no hidden allocation leak/trap |
| `Some` bundle dropped, `Some(_)`, missing raw/allocation/domain/slot cleanup | non-Discardable rejection |
| live `ref<read,H>` at `destroy` or live ordinary`life` loan | exclusive ending authority unavailable, reject |
| stale `tail` ptr reloan after `destroy`, after deallocate, or fresh same address | liveness/provenance check reject |
| second destroy/finalize/deallocate | non-Copy consumed/root ended, reject |
| `into_slot` with wrong size/alignment or live occupancy | reject, no forged/partial occupancy |
| wrong BackingRegion / non-full Storage with`deallocate` | reject if provably wrong; unproved matching cannot be accepted as safe |
| `deallocate` with live root, slot or raw fragment | full raw occupancy unavailable, reject |
| `head@payload`, ptr/ref-base `@field`, general/unbounded additional heap node | Draft17.24 one-root source baselineではoutside; Draft17.26は上記の静的second same-H allocation **だけ**を別途admit。payload/ptr-fieldやunbounded/third allocationは依然outside |
| still-linked head ptr at tail EndRoot | ptr is nonblocking; unlink is product witness obligation, **not** invented lifetime-safety error |
| arbitrary `Result` / general `Layout<T>`, external allocator, FFI | separate source decision remains Deferred |
| allocation internal failure with partial resource | no partially published authority or raw claim; atomic `None` contract |
| positive that only a host hook allocates/frees | anti-gaming FAIL, not evidence of NewLang source responsibility |

Draft17.24's one-root source profile **did not license multiple live allocated
nodes**. Draft17.26 above admits **only** a separately specified finite
two-trial/same-H/nested-match, maximum two simultaneous allocated root
composition. This does **not** license arbitrary/more live roots, a
general allocator, pointer ownership policy, detach, traversal,
recursive deletion, concurrency, general pointer arithmetic,
C ABI/FFI or cJSON.
If implementation later proves this closed mapping requires changing
BackingRegion disjointness, occupancy conservation, ptr incarnation,
domain ending, full-range deallocation or hidden dependencies, this candidate
must be returned to independent M/Coordination rather than weakened.

### Draft 17.26 closed nested two-allocation H source profile

This **source-only cardinality/lexical nesting extension** admits one complete
`fn main() -> unit` using **two and only two distinct syntactic
`try_allocate_one<H>()` sites**, the second under the first
`Some` arm. Both invoke the *same* already registered closed builtin for the
*same completed nominal H*. All existing §§3.1–3.4,10–14,16.1/16.3,17.1,19.1,
26 and 27 rules are reused unchanged. No general factory, new pattern/tuple,
generic allocator, destructor, loop or implicit placement operation.

- Each success creates one **fresh** `BackingRegion` `R`,
  `Allocation(R)`, exactly matching full-range `Storage(R)`, and after
  `into_slot<H>` / `lifetime_domain()` / `initialize` a **fresh**
  typed root incarnation `O` and governing `D`. Two overlapping
  successes satisfy `R_h != R_t`, `O_h != O_t`, `D_h != D_t`,
  disjoint live abstract backing bytes and no cross-owner substitution.
  Numeric temporary IDs from different conditional worlds are not
  identity equalities; preserve origin/path/world qualification.
- The outer `Some(head_bundle)` destructures `OneBacking` into unique
  `Allocation_h` and full raw_h. Moving the `allocation` binding to
  `allocation_h` keeps the original owner available in the nested branches,
  while a nested `Some(tail_bundle)` may bind the same exact
  `OneBacking { allocation, raw }` field-name shorthand in a **new lexical
  scope**, then move to `allocation_t`.
  Each owner/slot/domain is consumed **exactly once in every normal arm in
  which that owner exists**. A branch that leaves a non-Discardable owner
  live/unused at scope exit is invalid; if outer non-Copy availability
  differs across join edges, §27.3 rejects the join.
- Both `None` cases are **failure-atomic**: first None creates neither R;
  second None creates no tail grant while head's `Allocation_h`,
  governed live root, and D_h remain available for explicit cleanup.
  A failing allocation may not silently consume any preexisting head owner.
- Head's `ptr_h` is reacquired under `loan_read(life_h)` using
  `ref_from_ptr(write,ptr_h,stable_h)`, then committed `w@next`
  `ref<write,Option<ptr<H>>>` through §17.1 exact ProjectionId.
  `replace` maps to `Change(L_h)` and conditional `Reset`.
  Link Copy `read(r@next)` keeps value/provenance/dependencies; its
  `Some(q)` is a `ptr<H>`, not a tail claim.
  `ref_from_ptr(read,q,stable_t)` MUST be nested in an
  ordinary `loan_read(life_t)` with matching D_t, never D_h.
  Pointer read/write/provenance/current-incarnation rules are unmodified.
- No root or independent fixed-child lifetime is ended by field write/unlink.
  All projected and root/tail refs end before their corresponding
  exclusive D loan. After `Some -> None`, the tail root is still live.
  Explicit matching `destroy` / `erase_slot` / `finalize_domain` /
  `deallocate` is required separately for each live root.
  Old ptr tokens can dangle after EndRoot but cannot become safely reloaned.

#### Complete three-path admitted-source candidate

```newlang
struct Node { next: Option<ptr<Node>>, payload: u8, }

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(head_bundle) => {
            let OneBacking { allocation, raw } = head_bundle;
            let allocation_h = allocation;
            let vacant_h = into_slot<Node>(raw);
            let life_h = lifetime_domain();
            let ptr_h = loan_read(life_h) { |stable_h|
                initialize(
                    vacant_h,
                    Node { next: Option<ptr<Node>>::None, payload: u8(1) },
                    stable_h
                )
            };

            match try_allocate_one<Node>() {
                None => {
                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
                Some(tail_bundle) => {
                    let OneBacking { allocation, raw } = tail_bundle;
                    let allocation_t = allocation;
                    let vacant_t = into_slot<Node>(raw);
                    let life_t = lifetime_domain();
                    let ptr_t = loan_read(life_t) { |stable_t|
                        initialize(
                            vacant_t,
                            Node { next: Option<ptr<Node>>::None, payload: u8(2) },
                            stable_t
                        )
                    };

                    let old_none = loan_read(life_h) { |stable_h|
                        let head_w = ref_from_ptr(write, ptr_h, stable_h);
                        replace(head_w@next, Option<ptr<Node>>::Some(ptr_t))
                    };
                    let observed = loan_read(life_h) { |stable_h|
                        let head_r = ref_from_ptr(read, ptr_h, stable_h);
                        read(head_r@next)
                    };
                    match observed {
                        None => { unit },
                        Some(q) => {
                            loan_read(life_t) { |stable_t|
                                let tail_r = ref_from_ptr(read, q, stable_t);
                                unit
                            }
                        },
                    };
                    let old_some = loan_read(life_h) { |stable_h|
                        let head_w2 = ref_from_ptr(write, ptr_h, stable_h);
                        replace(head_w2@next, Option<ptr<Node>>::None)
                    };

                    let empty_t = loan_exclusive_read(life_t) { |ending_t|
                        destroy(ptr_t, ending_t)
                    };
                    let full_t = erase_slot<Node>(empty_t);
                    finalize_domain(life_t);
                    deallocate(allocation_t, full_t);

                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
            }
        },
    }
}
```

This is a **newly proposed spec-source witness, NOT current
production/native execution evidence**. Its `Option<OneBacking>`
consuming match returns unit on every normal edge; both nested
arms consume first-success responsibility, and the second Some
also consumes second-success responsibility. The same nominal H
is used twice, without register/completion duplication.
The only change from Draft17.25 is bounded second-allocation
**source eligibility**.

#### Future falsification/control matrix — NOT test/CI implementation

| Case | Normative/source expectation or future evidence |
| --- | --- |
| first `None` | no second allocation/typed roots/domain/free |
| second `None` | one first-root EndRoot, one exactly matched free, no tail owner |
| both `Some` | two disjoint simultaneous R/D/root identities, heap head link holds actual heap-tail ptr; two matched frees |
| duplicate, omit or cross-use A_h/A_t/Storage | nonCopy availability / full-range / BackingRegion mismatch reject |
| use wrong D_h for tail reloan/destroy | same-governing-domain rule reject |
| first-None path fabricates head claims | reject, no success grant |
| one normal nested branch consumes head owner, other does not | §27.3 outer availability join mismatch reject |
| read-only head ref used for write | §11 mode amplification reject |
| head link Copy treated as tail owner/deref | invalid authority; ptr token alone carries no release or safe ref |
| live ref at EndRoot; stale q reloan after tail EndRoot | scope/ending or §10.1 current-liveness violation reject |
| `Some -> None` link write | root/field incarnation preserved, conditional occurrence Reset and Change(L_h), no tail EndRoot |
| accidentally equal numeric IDs across nested worlds | no equality proof; preserve world-qualified semantic identities |
| two-H source accepted by future checker but backend unsupported | implementation coverage limitation, not new core law |
| arbitrary third heap root/unbounded allocations | outside this bounded source profile, not generally an unsafe language operation |
| observer injects authority or repairs native link | anti-gaming FAIL; only checked source-backed runtime work counts |

Separate actual-source negative diagnostics from checked-only/programmatic
identity attacks and generated-C corruption controls.
No frozen cJSON/preregistration/oracle change or next-track start.

## 3.2b Draft 17.30 — exact five original heap H roots and three fixed pointer-field source substrate

**ADOPTED / CANONICAL — Compiler Issue #234, PR #235.** This is an additive,
source-admission-only, finite profile, not an assertion that Draft17.29
already admits five roots or that any current compiler has parsed/executed
the source example. It selects the *pre-detach* heap graph substrate only.
The two-root one-link profile of Draft17.29 remains unchanged and valid;
none of §18.1a/b/c producer/recipient/LiveTail source routes is automatically
generalized to the three-link/five-root H. No middle-B detach, owner adoption,
recursive delete, delayed custody, extra function, concurrent publication
or full cJSON North Star PASS is in this selection.
Only the separately introduced later §3.2b.6, when selected by CURRENT_SPEC Draft17.36, admits a closed all-live C-tail unlink alternative after the original six-Change setup; this Draft17.30 paragraph remains a historical statement of its own limited adoption.

### 3.2b.1 Exact finite lexical/nominal source additions

For a *single* semantic compilation unit and exactly one completed recursive
nominal H, admit the following **one additional alternative** to §16.3's
one-link H declaration:

~~~text
bounded_five_root_three_link_H :=
  'struct' H '{'
    'next'  ':' 'Option<ptr<H>>' ','
    'prev'  ':' 'Option<ptr<H>>' ','
    'child' ':' 'Option<ptr<H>>' ','
    'payload' ':' 'u8' [',']
  '}'
~~~

The three named field declarations are **three separate actual committed
fixed-subobject places**, with three distinct compiler-owned opaque
ProjectionIds, stable field identities/known-disjoint sibling relations,
and the *same* enclosing typed H root incarnation. They are not alias
spellings for a single slot, not compiler-emitted fake C fields and not
independent lifetime roots. Their labels and order select this specific
frozen cJSON source profile; they do **not** establish owner/release policy
or permanent ABI offsets/layout. No sixth field, second recursive nominal,
different self-pointer target, generic field, non-pointer owner field,
source-visible forward header, repetition/array shorthand or general
struct declaration is admitted. H completion remains transactional under
§16.3.1–6: create one stable H header, resolve each `ptr<H>` against the
same H, reject value-containment cycles, complete all four fields once,
rollback the *entire* incomplete declaration on any error. Exactly
complete H has `Copy=true, Discardable=true`: three separate
`Option<ptr<H>>` Copy/Discardable fields and one u8. No recursive by-value
H occurs.

One additional **single exact** allocation-source shape, rather than
general allocator access: one `fn main()->unit` has exactly **five
syntactically distinct**, strictly nested, known
`try_allocate_one<H>()` expressions. Site i+1 occurs only inside site i's
`Some` arm and executes only after original success i. Each `Some`
whole-destructures its own nonCopy `OneBacking` into its original unique
`Allocation(R_i)` and full-range nonempty `Storage(R_i)`, uses the existing
§3.4 `into_slot<H>` exact layout check, creates an original independently
governing `LifetimeDomain D_i`, then whole `initialize` to one typed
root O_i/ptr_i; `None` must create **no** extra owner and all previously
succeeded sites on that branch must explicitly recover full raw/finish
D/deallocate. All five R_i/O_i/D_i/A_i are **different origin identities**;
each newly allocated region must be disjoint from every currently live
original R_j. A compiler-internal numeric ID equality across branches
or distinct analysis worlds is never a source proof of equality/alias.
A sixth site, reversed/independent/recursive allocation, arbitrary
unbounded loop, general-purpose allocator, third-party region import,
heap-owner registration or synthetic creation is NOT source-admitted.

For this completed three-link H, extend §17.1's existing **bounded,
mode-preserving ref-base field source category only**:
`ref_name@next`, `ref_name@prev`, `ref_name@child`, each resolving from
`ref<read,H>` to the corresponding `ref<read,Option<ptr<H>>>`,
and likewise `ref<write,H>` to `ref<write,Option<ptr<H>>>`.
`read(ref_name@field)` and `replace(ref_name@field, Some/None)`
retain the existing exact §17.1/§17.4 source meaning, using the
selected field's *distinct* ProjectionId and the caller's explicit
current domain-backed H ref. For completeness, existing direct-local
`local_name@field` Copy read and `loan_write(local_name@field)`
may select exactly those three committed fields when the local is
itself the completed three-link H (not a heap `ptr<H>`).
No `@payload`, ptr-base deref, `r.field`, general field overload,
implicit borrow, write from read, `exclusive` upgrade or noalias.
A derived ordinary ref remains non-escaping and dependent on its
root's correct D-scoped loan. Permission/access/liveness/provenance
conditions of §10.1 and §11 remain entirely unchanged.

### 3.2b.2 Independent field current value and conditional occurrence laws

Let one current live H root O_A have fixed fields
L_next, L_prev, L_child. Their identities are pairwise distinct,
fixed within O_A, and sibling-disjoint for §13.5a/b dependencies.
Each has its **own** current `Option<ptr<H>>` sum root and, when
Some, its own current conditional payload occurrence P_field.
`replace(w@next,Some(ptr_B))` must apply
`Change(L_next)+Reset(L_next)`, preserve O_A and all three
fixed-field incarnations, invalidate only dependent OLD `next`
current-value/conditional-occurrence facts plus necessary overlapping
ancestor facts, and leave `prev`/`child` disjoint sibling value and
occurrence facts intact. The analogous rules apply separately to
`prev` and `child`. Same old/new pointer address still creates a fresh
Some payload occurrence under §26.7. A current projected/payload ref
whose dependency is invalidated may NOT survive the change; unclear
alias or `Unknown` is conservatively a blocker. An ordinary
`ref<write,H>` is **not exclusive**. The read and replace effects
and any *known direct function* call that already exists in this
single unit must use opaque per-field projection identity,
body-sensitive post-state substitution and alias-aware checks;
this substrate selects **no new function body/typed owner summary
source**.

A Copy `ptr<H>` stored in any link preserves original target
provenance but is NOT an owning edge, live loan, or release authority,
and by itself does not block target EndRoot. Copying a whole current
`Option<ptr<H>>` does not create or prolong the active field payload
occurrence identity. An old **payload-dependent ref** cannot survive
the old occurrence's Reset, while an old copied `ptr<H>` may still
point to a live target and be safely reloaned **only with** fresh
valid §10.1 current-root/correct-D/access/stability proof; it never
upgrades to A/D/Storage. The five unique nonCopy A_i/D_i remain
held by their original branch-local owner bindings through this
pre-detach positive witness. Nothing here implies cJSON's
`next/prev/child` field values form an ownership graph.

### 3.2b.3 Exact five-site full source-shaped positive witness

**ADOPTED SOURCE CONTRACT: NOT supported by the production compiler/native
yet and NOT a cJSON port.**
No source macro/`SET` pseudo-intrinsic, host-injected checker fact,
privileged semantic hook, reused physical proxy root or unchecked
per-hop repair appears. The source uses existing individual
`loan_read`, `ref_from_ptr(write,...,stable)`, resolved `@field`,
ordinary `replace`, original EndRoot/full Storage recovery and
explicit matched deallocation. The only new admissions are this
exact 5-site/four-field H shape and expanded field eligibility.
The checkpoint is reached **before any detach/adoption operation**.
Cleanup after that checkpoint is normal independent memory
responsibility discharge; copied links may become dangling tokens
but are never dereferenced, reborrowed or used for release.

~~~newlang
struct Node {
    next: Option<ptr<Node>>,
    prev: Option<ptr<Node>>,
    child: Option<ptr<Node>>,
    payload: u8,
}

fn main() -> unit {
    match try_allocate_one<Node>() {  // independent allocation site 1: src
        None => {
            unit
        },
        Some(bundle_src) => {
            let OneBacking { allocation, raw } = bundle_src;
            let allocation_src = allocation;
            let vacant_src = into_slot<Node>(raw);
            let life_src = lifetime_domain();
            let ptr_src = loan_read(life_src) { |stable_src|
                initialize(vacant_src, Node {
                    next: Option<ptr<Node>>::None,
                    prev: Option<ptr<Node>>::None,
                    child: Option<ptr<Node>>::None,
                    payload: u8(1)
                }, stable_src)
            };
            match try_allocate_one<Node>() {  // independent allocation site 2: A
                None => {
                    let empty_src = loan_exclusive_read(life_src) { |ending_src|
                        destroy(ptr_src, ending_src)
                    };
                    let full_src = erase_slot<Node>(empty_src);
                    finalize_domain(life_src);
                    deallocate(allocation_src, full_src);
                    unit
                },
                Some(bundle_A) => {
                    let OneBacking { allocation, raw } = bundle_A;
                    let allocation_A = allocation;
                    let vacant_A = into_slot<Node>(raw);
                    let life_A = lifetime_domain();
                    let ptr_A = loan_read(life_A) { |stable_A|
                        initialize(vacant_A, Node {
                            next: Option<ptr<Node>>::None,
                            prev: Option<ptr<Node>>::None,
                            child: Option<ptr<Node>>::None,
                            payload: u8(2)
                        }, stable_A)
                    };
                    match try_allocate_one<Node>() {  // independent allocation site 3: B
                        None => {
                            let empty_A = loan_exclusive_read(life_A) { |ending_A|
                                destroy(ptr_A, ending_A)
                            };
                            let full_A = erase_slot<Node>(empty_A);
                            finalize_domain(life_A);
                            deallocate(allocation_A, full_A);
                            let empty_src = loan_exclusive_read(life_src) { |ending_src|
                                destroy(ptr_src, ending_src)
                            };
                            let full_src = erase_slot<Node>(empty_src);
                            finalize_domain(life_src);
                            deallocate(allocation_src, full_src);
                            unit
                        },
                        Some(bundle_B) => {
                            let OneBacking { allocation, raw } = bundle_B;
                            let allocation_B = allocation;
                            let vacant_B = into_slot<Node>(raw);
                            let life_B = lifetime_domain();
                            let ptr_B = loan_read(life_B) { |stable_B|
                                initialize(vacant_B, Node {
                                    next: Option<ptr<Node>>::None,
                                    prev: Option<ptr<Node>>::None,
                                    child: Option<ptr<Node>>::None,
                                    payload: u8(3)
                                }, stable_B)
                            };
                            match try_allocate_one<Node>() {  // independent allocation site 4: C
                                None => {
                                    let empty_B = loan_exclusive_read(life_B) { |ending_B|
                                        destroy(ptr_B, ending_B)
                                    };
                                    let full_B = erase_slot<Node>(empty_B);
                                    finalize_domain(life_B);
                                    deallocate(allocation_B, full_B);
                                    let empty_A = loan_exclusive_read(life_A) { |ending_A|
                                        destroy(ptr_A, ending_A)
                                    };
                                    let full_A = erase_slot<Node>(empty_A);
                                    finalize_domain(life_A);
                                    deallocate(allocation_A, full_A);
                                    let empty_src = loan_exclusive_read(life_src) { |ending_src|
                                        destroy(ptr_src, ending_src)
                                    };
                                    let full_src = erase_slot<Node>(empty_src);
                                    finalize_domain(life_src);
                                    deallocate(allocation_src, full_src);
                                    unit
                                },
                                Some(bundle_C) => {
                                    let OneBacking { allocation, raw } = bundle_C;
                                    let allocation_C = allocation;
                                    let vacant_C = into_slot<Node>(raw);
                                    let life_C = lifetime_domain();
                                    let ptr_C = loan_read(life_C) { |stable_C|
                                        initialize(vacant_C, Node {
                                            next: Option<ptr<Node>>::None,
                                            prev: Option<ptr<Node>>::None,
                                            child: Option<ptr<Node>>::None,
                                            payload: u8(4)
                                        }, stable_C)
                                    };
                                    match try_allocate_one<Node>() {  // independent allocation site 5: dst
                                        None => {
                                            let empty_C = loan_exclusive_read(life_C) { |ending_C|
                                                destroy(ptr_C, ending_C)
                                            };
                                            let full_C = erase_slot<Node>(empty_C);
                                            finalize_domain(life_C);
                                            deallocate(allocation_C, full_C);
                                            let empty_B = loan_exclusive_read(life_B) { |ending_B|
                                                destroy(ptr_B, ending_B)
                                            };
                                            let full_B = erase_slot<Node>(empty_B);
                                            finalize_domain(life_B);
                                            deallocate(allocation_B, full_B);
                                            let empty_A = loan_exclusive_read(life_A) { |ending_A|
                                                destroy(ptr_A, ending_A)
                                            };
                                            let full_A = erase_slot<Node>(empty_A);
                                            finalize_domain(life_A);
                                            deallocate(allocation_A, full_A);
                                            let empty_src = loan_exclusive_read(life_src) { |ending_src|
                                                destroy(ptr_src, ending_src)
                                            };
                                            let full_src = erase_slot<Node>(empty_src);
                                            finalize_domain(life_src);
                                            deallocate(allocation_src, full_src);
                                            unit
                                        },
                                        Some(bundle_dst) => {
                                            let OneBacking { allocation, raw } = bundle_dst;
                                            let allocation_dst = allocation;
                                            let vacant_dst = into_slot<Node>(raw);
                                            let life_dst = lifetime_domain();
                                            let ptr_dst = loan_read(life_dst) { |stable_dst|
                                                initialize(vacant_dst, Node {
                                                    next: Option<ptr<Node>>::None,
                                                    prev: Option<ptr<Node>>::None,
                                                    child: Option<ptr<Node>>::None,
                                                    payload: u8(5)
                                                }, stable_dst)
                                            };
                                            // Pre-detach checkpoint: exactly five original live roots;
                                            // distinct R_src/R_A/R_B/R_C/R_dst and D_src/D_A/D_B/D_C/D_dst.
                                            // dst.child stays None from its whole initial construction.
                                            let old_src_child = loan_read(life_src) { |stable_src_child|
                                                let w_src_child = ref_from_ptr(write, ptr_src, stable_src_child);
                                                replace(w_src_child@child,
                                                    Option<ptr<Node>>::Some(ptr_A))
                                            };
                                            let old_A_prev = loan_read(life_A) { |stable_A_prev|
                                                let w_A_prev = ref_from_ptr(write, ptr_A, stable_A_prev);
                                                replace(w_A_prev@prev,
                                                    Option<ptr<Node>>::Some(ptr_C))
                                            };
                                            let old_A_next = loan_read(life_A) { |stable_A_next|
                                                let w_A_next = ref_from_ptr(write, ptr_A, stable_A_next);
                                                replace(w_A_next@next,
                                                    Option<ptr<Node>>::Some(ptr_B))
                                            };
                                            let old_B_prev = loan_read(life_B) { |stable_B_prev|
                                                let w_B_prev = ref_from_ptr(write, ptr_B, stable_B_prev);
                                                replace(w_B_prev@prev,
                                                    Option<ptr<Node>>::Some(ptr_A))
                                            };
                                            let old_B_next = loan_read(life_B) { |stable_B_next|
                                                let w_B_next = ref_from_ptr(write, ptr_B, stable_B_next);
                                                replace(w_B_next@next,
                                                    Option<ptr<Node>>::Some(ptr_C))
                                            };
                                            let old_C_prev = loan_read(life_C) { |stable_C_prev|
                                                let w_C_prev = ref_from_ptr(write, ptr_C, stable_C_prev);
                                                replace(w_C_prev@prev,
                                                    Option<ptr<Node>>::Some(ptr_B))
                                            };
                                            // At this exact point seven current cJSON facts hold:
                                            // src.child=A; A.prev=C; A.next=B; B.prev=A;
                                            // B.next=C; C.prev=B; dst.child=None.
                                            // A.prev=C is the FIRST-CHILD TAIL SHORTCUT, not A.prev=None.
                                            // No B detach, no adoption, no other graph mutation.
                                            // Test-end cleanup ONLY. Copy ptr links can dangle and
                                            // are never dereferenced or reloaned after target EndRoot.
                                            let empty_dst = loan_exclusive_read(life_dst) { |ending_dst|
                                                destroy(ptr_dst, ending_dst)
                                            };
                                            let full_dst = erase_slot<Node>(empty_dst);
                                            finalize_domain(life_dst);
                                            deallocate(allocation_dst, full_dst);
                                            let empty_C = loan_exclusive_read(life_C) { |ending_C|
                                                destroy(ptr_C, ending_C)
                                            };
                                            let full_C = erase_slot<Node>(empty_C);
                                            finalize_domain(life_C);
                                            deallocate(allocation_C, full_C);
                                            let empty_B = loan_exclusive_read(life_B) { |ending_B|
                                                destroy(ptr_B, ending_B)
                                            };
                                            let full_B = erase_slot<Node>(empty_B);
                                            finalize_domain(life_B);
                                            deallocate(allocation_B, full_B);
                                            let empty_A = loan_exclusive_read(life_A) { |ending_A|
                                                destroy(ptr_A, ending_A)
                                            };
                                            let full_A = erase_slot<Node>(empty_A);
                                            finalize_domain(life_A);
                                            deallocate(allocation_A, full_A);
                                            let empty_src = loan_exclusive_read(life_src) { |ending_src|
                                                destroy(ptr_src, ending_src)
                                            };
                                            let full_src = erase_slot<Node>(empty_src);
                                            finalize_domain(life_src);
                                            deallocate(allocation_src, full_src);
                                            unit
                                        },
                                    }
                                },
                            }
                        },
                    }
                },
            }
        },
    }
}
~~~

**Actual source-positive obligations, not runtime measurements:** At the
checkpoint the current field semantic values must be:
`src.child=Some(A)`, `A.prev=Some(C)` (the exact *first child's prev
tail shortcut*), `A.next=Some(B)`, `B.prev=Some(A)`,
`B.next=Some(C)`, `C.prev=Some(B)` and `dst.child=None` from
its initialization. These are **six populated pointer-link facts plus
one empty destination fact**, source established by six independent
scoped ref-projection / replace operations on five actual live H roots.
This graph has *five original simultaneously live allocations*. It
does not implement cJSON traversal or a B detach/adoption operation.
With all those loans expired, no typed-reference access to freed
roots occurs in teardown. Outstanding Copy tokens stored inside
still-live roots may become dangling; §10.1 forbids reloan after
their targets EndRoot, but persistent ptr tokens alone do not block
explicit separate destruction. A compiler that cannot prove a
particular current O/R/D or field write must reject (precision
failure, not a permission to fabricate a safe proof).

**Failure-world responsibility table (all paths fully accounted):**

| First failing site | Original successful grants | Exact releases | Outcome |
| --- | --- | --- | --- |
| #1 src | none | 0 | no graph or live authority |
| #2 A | src | 1: src | no synthetic A |
| #3 B | src, A | 2: A, src | A/src each EndRoot/full raw/finalize/free |
| #4 C | src, A, B | 3: B, A, src | no C or dst grant |
| #5 dst | src, A, B, C | 4: C, B, A, src | no dst grant |
| no failure | src, A, B, C, dst | 5: dst, C, B, A, src **after** checkpoint | all original roots/allocations freed exactly once |

For every success site the only grants are one fresh complete
`OneBacking` (original A+full Storage) then the corresponding typed
root/Domain, with full typed occupancy never overlapping an owned
full raw claim. At each failure, no new nonCopy responsibility
appears and all existing original A_i/D_i are available and
explicitly consumed on that branch. At all successful normal exits
no A_i, D_i, slot or full raw is left Available/stranded;
existing §18.3/§27.3 normal availability joins apply. No hidden
destructor, implicit Drop or exception unwind is assumed.
Source-level `replace` old link values are `Option<ptr<H>>` Copy and
Discardable; they are NOT transferable nonCopy owner receipts.

### 3.2b.4 Required adversarial rejection and scope limitations

| Adversarial source/state | Required result and classification |
| --- | --- |
| `try_allocate_one<H>()` sixth syntactic site, or sixth R introduced as original by Copy/pointer alias | **SOURCE REJECT** if extra site; **SEMANTIC REJECT** synthetic/double backing claim. No implicit grant. |
| Allocator returns same live R for two `Some` successes, aliases full raw or clones nonCopy A_i | **SEMANTIC REJECT** or fail-closed platform-boundary violation under §3.1/3.2; not made safe by a different variable name. |
| `ref_from_ptr(write, ptr_B, stable_A)` with equal H static type | **SEMANTIC REJECT** (§10.1 wrong governing D); ordinary write-ref cannot substitute for correct stability. |
| Ending O_A with `Allocation_B`, `Storage_A`, or `D_C`, or consuming A_i twice | **SEMANTIC REJECT** wrong original identity/full R/nonCopy availability; Copy ptr does not own B. |
| `root_w@payload`, `root_w@unknown`, `ptr_A@next`, other nominal, not-yet-completed H | **SOURCE/SEMANTIC REJECT**: only three exact resolved fixed pointer fields from proper scoped H ref; no fallback or ptr deref. |
| Treat A.next and A.prev as the *same* projected place/ProjectionId, or assume they are different physical allocations | **SEMANTIC/COMPILER UNSOUND**: distinct sibling fixed places inside *one* O_A; not extra regions. |
| Read/match Some from A.next, retain occurrence-dependent `ref` and then `replace(A.next,None)` | **SEMANTIC REJECT** of surviving old payload dependency (§26.7); a copied standalone ptr may remain valid if target still live but cannot preserve old payload occurrence. |
| Call `destroy(ptr_A,ending_A)` with A-dependent scoped `ref` still live, or derived field ref leaves loan scope | **SEMANTIC REJECT** (§10/§11/§13/§18.8). |
| Lose Allocation_B/Domain_B on #4 NULL branch, or normal-join path has A/D Available on only one edge | **SEMANTIC REJECT** nonDiscardable normal-exit/§27.3; no leaked hidden destructor. |
| Use a copied link ptr as a recipient ownership receipt or recover Storage_B while O_B remains live | **SEMANTIC REJECT** authority/occupancy mismatch; stored ptr is nonowning locator only. |
| `ref<read,H>@child` used as write destination, or may/Unknown root/member alias assumed noalias | **SEMANTIC REJECT / conservative precision REJECT**; ordinary ref<write> nonexclusive. |
| Correctly safe link wiring but a wrong cJSON list invariant (e.g. `A.prev=None` instead of C) | **APPLICATION POLICY / FUTURE ORACLE FAILURE**, NOT by itself a NewLang memory-safety rejection. |

This finite source contract **does not** infer true list membership,
parent ownership, reference-vs-owning child semantics, recursive
cleanup order, or cJSON unlink rules. The precise seven facts are
an application test oracle. A verifier may reject more source programs
than semantically safe ones when current world/field/alias facts are
Unknown; it must never treat Unknown as free authority.
There is NO new semantic rule letting a live `Storage` overlap a
typed root, `ptr<H>` dereference, automatic root-transfer, hidden
scope extension, ref noalias, or a link become an owner.

### 3.2b.5 §4.2 Gate A–D / alternatives / no-foreclosure

**Current normative:** Draft17.29 §3.2 precisely two nested
same-H fallible sites; §16.3 exactly one committed recursive
Option ptr field plus u8; §17.1 fixed mode-preserving H field
projection, §17.4/§26.7 exact Change/Reset; §§3.1–3.4/
10–14/18/27 root/backing/domain/availability; DI-009/010/011/012/013.
None already source-admits third/fourth/fifth site or
second/third fixed link.

**Historical / non-normative:** experimental SurfaceDraft1/1.1
general aggregate/field and explicit allocator/source sketches,
former `requires fn`/unchecked bridges; early module/private receiver
break-test's `@` ref projection; M0 front-end implemented those
experimental fields but deliberately omitted Allocation/Domain/
destroy; historic Draft17.21 first self-recursive H completion,
Draft17.22 punctuation adjudication (Issue #150/PR #151),
Draft17.23/25 scoped field restrictions and Draft17.26 two-site
adoption. Past full M9 chat archive has not been exhaustively audited.
These experiments inform this bounded additive selection but are
NOT silently adopted as general syntax/authority.

**Gate C choices:**
- (A) **INTENTIONALLY EXTEND SOURCE ONLY — selected and adopted**:
  exactly five same-H static nested fallible sites and one precise
  three named fixed pointer-field H alternative, mode-preserving
  projection for all three. **KEEP** distinct original A/R/O/D,
  §16.3 transactional H completion, separate field ProjectionIds,
  ptr nonowning provenance, §13/17/26 dependencies and conservative
  direct-call semantics.
- (B) **DEFER** retain existing two-site/one-link shape and use
  general/raw allocator, synthetic C proxy fields, runtime registry,
  `requires`/per-hop unchecked or generic user-defined `Owner<T>`
  to claim equivalence: it cannot prove five-original-root current
  source or three independent typed subobject projection with
  the preregistered zero per-hop unchecked fidelity criterion.
- (C) **DEFER** broad general N-site allocation, arbitrary
  recursive record/field/visibility type construction, universal
  field mutation, graph owner contract, implicit cJSON cleanup,
  FFI, threads and modules. No core invariant must change for
  the narrow profile; generalization is a separate design issue.
- (D) **HOLD** only if a further soundness review identifies an
  unavoidable original R/O/D overlap/conditional-occurrence
  contradiction not addressable by the existing §3/§10–14/§17/§26
  mechanisms, or if the specified source identity cannot be
  proven without host-seeded type-only authority. No such
  contradiction was established by this bounded M design.

**Blast radius / no-foreclosure:** additive source eligibility
(5 nested sums and three committed H fields) affects AST
declaration completion, exact field ProjectionId metadata,
per-field current-memory Change/Reset, branch-specific A/D
world identities, checker precision and **future** C emission
for five originals; independent formal/Red Team/native observers
would need separate authorizations to test it. It does **not**
change layout/ABI commitments or make `@` field into indirect
pointer deref, introduce new lifetime/owner semantics,
increase general accepted allocation count outside this profile,
or automatically authorize §18.1a/b/c arbitrary three-field
owner producer/adopter. The future fixed cJSON target still
requires separately established middle-B detach/adoption and
North Star scoring. Product target, topology >=5/6,
B1–B8 corpus, human-obligation L/R/P/V/C and anti-gaming
rules remain UNCHANGED. Source substrate acceptance alone
is not five-root compiler/native execution or cJSON PASS.

### 3.2b.6 Draft 17.36 C748 — exact all-live last-C unlink by three further Changes

**ADOPTED / BOUNDED when CURRENT_SPEC selects Draft17.36; source admission only; no semantic memory-law replacement.** This is a second
**closed positive source shape** within the same existing `§3.2b` one-unit/five-original/three-field H
source family, preserving the earlier `§3.2b.3` six-Change source in full. It is *not* a general
seventh-through-ninth `replace` budget, permission to update arbitrary graph links or a source assertion
that list membership is a compiler-tracked owner relation. It is normative **only on an adopted branch whose `CURRENT_SPEC` explicitly selects Draft17.36**.

**Exact shared prefix:** Reuse the whole syntactically complete source of `§3.2b.3` through the fifth
`Some(bundle_dst)` : five static properly nested `try_allocate_one<Node>()` sites, five separate and
original `R_i/O_i/Allocation_i/Domain_i/Storage_i` and the exact four-field
`Node{next,prev,child:Option<ptr<Node>>,payload:u8}` . On the all-five-success path first perform the same
**six** authenticated `replace` operations in the original source order:
1. `src.child: None → Some(ptr_A)`;
2. `A.prev: None → Some(ptr_C)` (head's cJSON cached tail);
3. `A.next: None → Some(ptr_B)`;
4. `B.prev: None → Some(ptr_A)`;
5. `B.next: None → Some(ptr_C)`;
6. `C.prev: None → Some(ptr_B)`.
The original `dst.child` remains `None` . Every original link value, field projection identity, root
current Fact and scope must be real source-issued evidence; no host expected value constitutes membership
or root authority.

**Exact only-new source insertion (three existing operations in three new nonescaping scopes):** In
`§3.2b.3` , immediately after the last `let old_C_prev = loan_read(life_C) {...};` source item and
**before** the existing `let empty_dst = loan_exclusive_read(life_dst) {...};` cleanup, insert *exactly*
these block items; all other tokens/arms of that complete source remain the same. These names are ordinary
fresh lexical bindings, and the snippet is not independently a full program:

~~~newlang
let old_B_next_unlink = loan_read(life_B) { |stable_B_unlink|
    let w_B_unlink = ref_from_ptr(write, ptr_B, stable_B_unlink);
    replace(w_B_unlink@next, Option<ptr<Node>>::None)
};
let old_A_prev_unlink = loan_read(life_A) { |stable_A_unlink|
    let w_A_unlink = ref_from_ptr(write, ptr_A, stable_A_unlink);
    replace(w_A_unlink@prev, Option<ptr<Node>>::Some(ptr_B))
};
let old_C_prev_unlink = loan_read(life_C) { |stable_C_unlink|
    let w_C_unlink = ref_from_ptr(write, ptr_C, stable_C_unlink);
    replace(w_C_unlink@prev, Option<ptr<Node>>::None)
};
~~~

The three **real old Copy values**, in that order, must be `old_B_next_unlink=Some(ptr_C)` ,
`old_A_prev_unlink=Some(ptr_C)` and `old_C_prev_unlink=Some(ptr_B)` . The new values are `None` ,
`Some(ptr_B)` and `None` , respectively. The old values are ordinary `Option<ptr<H>>` Copy/Discardable
packages, **not** Allocation, Domain, lifetime, receipt or reference grants. `Some(ptr_B)` is copied from
the *real, still-live* B original, never synthesized from matching address bits or a neighboring branch's
numeric ID. `ref_from_ptr(write,ptr_B,stable_B_unlink)` , the A version and the C version each need
current root/incarnation, correct **own** governing D, ordinary write-backed access, valid
range/provenance and scope. No new read→write upgrade, exclusive authority or noalias is inferred.

**Existing semantic-law obligations, unchanged:** Every scoped write applies existing §17.4
lifetime-preserving `replace` and §§13.5a/b,26.6–7 `Change(L_field)+Reset` . Only that original field's
previous current-value and conditional `Some` occurrence, plus necessary overlapping ancestors, may be
invalidated; disjoint siblings and root/field incarnations are retained. `B.next` , `A.prev` and `C.prev`
are different dependent places on **three different real original roots**, whose fixed indices, opaque
ProjectionIds and ValueFacts may not be aliased or inferred by numeric coincidence. No ref depending on
the prior `Some` occurrence crosses its Reset. Each `loan_read(D_i)` and its derived H/field refs end
normally before the next potentially conflicting action and before any `loan_exclusive_read(D_i)`
/EndRoot. All five real `Allocation_i` and `LifetimeDomain_i` bindings remain available and **are not
moved or consumed by the link operations**.

**Exact all-success after-state / value distinction:** `src.child=Some(A)` ; `A.next=Some(B)` ;
`B.prev=Some(A)` ; `B.next=None` ; `A.prev=Some(B)` as the true live last member;
`C.next=None, C.prev=None, C.child=None` , and `dst.child=None` . Thus the *application* list rooted in
src has members `[A,B]` and tail cache B, while original C is **alive, independently owned, no longer a
member**, with no new recipient owner. Its original `ptr_C/Allocation_C/Domain_C` are still valid until
the unchanged terminal cleanup. Its former copied link ptr tokens may survive as nonowning values but
cannot substitute for membership or future valid ref acquisition. **Memory safety and policy correctness
are separate:** §3.2b does not prove arbitrary membership, list ordering or public API guarantees. Between
the three changes the link structure is temporarily inconsistent; this closed source selects **no
callback/reentrancy, public exposure, concurrency or transaction** during the sequence. Future code with
externally observable intermediate states needs a separate design and cannot assume this sequence is
atomic.

**The exact nine-Change source and old six-Change source coexist, no other profile added:** On the
original all-success arm, all scopes close, then the original §3.2b.3 matching `dst → C → B → A → src`
destroy/erase_slot/finalize_domain/deallocate source executes **unchanged**. The all-success execution has
**nine** genuine link Changes before any original EndRoot and exactly **five** matching releases; no new
allocation/recoverable-failure operation or additional ownership world. The original six-Change fully
admitted source is still an independent alternative; any arbitrary seven/eight/new order/new target/new
field/new root/early C free/append source is **not** admitted by this bounded source selection and is
not declared intrinsically memory-unsafe solely for falling outside it. Each of the five allocation-None
arms stays **byte-for-byte unchanged** and explicitly consumes exactly its original successful
predecessors (0,1,2,3,4), with no extra Changes; no synthetic grant, hidden Drop, or relaxation of normal
branch nonCopy joins.

| First failing allocation | Original live grants | Exact releases; added Changes |
| --- | --- | --- |
| #1 src | none | 0; none |
| #2 A | src | 1 src; none |
| #3 B | src,A | 2 A,src; none |
| #4 C | src,A,B | 3 B,A,src; none |
| #5 dst | src,A,B,C | 4 C,B,A,src; none |
| no failure | src,A,B,C,dst | 5 dst,C,B,A,src; exactly six old plus three new Changes while all five live |

**Expected adversarial controls (future predictions, NOT run or granted implementation authority):**
- **Semantic safety rejection / fail-closed precision:** `ptr_B` under `stable_A` , wrong `D_C` for A,
  ended root or stale backref, old conditional payload-dependent ref retained over any Reset, forged
  root/child/field/incarnation/ValueFact/current, foreign world/node ID, duplicate or lost
  Allocation/Domain/Storage, changing an occupied slot's owner, H1–H4 missing teardown, cross-owner
  release, unexpected sixth original.
- **Source-profile unsupported by this bounded selection (not necessarily unsafe by core):** seventh-only A.prev
  idempotent Change, out-of-order/missing one of these three writes, interleaved arbitrary graph call,
  other field/name or root, five-root `@payload` scalar read, early C EndRoot, append dst, general
  scan/traversal, owner transfer/adopter and general library ABI. Do not silently widen the current five-H
  closed profile from this one positive.
- **Application-policy failure even if memory-safe:** leaving `A.prev=C` after `B.next=None` when C
  remains alive but is no longer reachable from A; setting `A.prev=B` without first fixing `B.next` ;
  retaining stale-but-**live** C as cached last, or changing links in the wrong order while another user
  can observe intermediate inconsistent state. These are distinct from a *later* freed-C UAF.
- **Post-free negative (future only, NOT new positive source):** a Copy `Some(ptr_C)` can be retained
  after C EndRoot, but using it to reborrow C (or write C's fields) after its actual C root/D/Backing has
  ended must reject; pointer bits and stale cached-tail metadata are not owner or liveness evidence.

**Finite implementation-proof cost boundary, not an implementation order:** P1382's fixed-main static
report locates current first predicted refusal at the seventh captured Change in definition CHECK
(\`captured_closure.c\` six-record limit), with six-bound \`semantic_internal.h\`
storage/validator/coverage and \`checked_c_five.c\` output. After a separate Coordination source selection
only, a faithful P implementation would need **one coherent existing per-field trace extended to cover
nine real source events and keep the selected six-old-case**, with source order,
original/field/current/old/new/loan/Reset and all five owner worlds independently validated before
physical C17. Merely increasing a count or injecting nine host receipts is unsafe.
OOM/rollback/no-clobber, source negatives, 0–5 guest allocation failures, actual physical old/new links,
static IDs/root, loss of previous conditional occurrence, and independent attack review remain separate.
Three added events incur added before/after source worlds, validator and C17 work. P1382's 1–3 P-day
estimate for one extra event is **unmeasured and cannot be multiplied as a reliable 3-event forecast**; if
trust/maintenance scope explodes or a second issuer/owner/CFG machinery is necessary, STOP to Coordination
and **DEFER** rather than relax a guard.

**Next-hop feasibility (not included in Draft17.36):** The correct all-live [A,B] cache and
isolated-but-live C offer a concrete finite next *separate* experiment: early terminal release of C using
its **existing original** ptr_C/Allocation_C/Domain_C and exact full-storage recovery; then append already
allocated original dst using bounded true B.next, dst.prev, A.prev Changes under the surviving original
D_B/D_dst/D_A (and no double-free C). Reading the **actual cached tail** and attempting a new ref after C
was really freed would be a later independent source/certificate control: the stale-C case must fail
§10.1, while an alive-but-nonmember cached ptr is a separate policy error. Early EndRoot, modified
5-success cleanup and append/cached-link match/call are **not selected here**, may require further finite
source and public evidence review and may be too costly; this section does **not** assert a Product PASS,
general graph/membership solver, issuer or ABI. Its feasibility provides a bounded causal follow-up
hypothesis rather than an unrelated nine-event fixture; Coordination must separately assess its cost and
demand.

**Historical Gate A–C and no-foreclosure:** This candidate deliberately **KEEPs** DI-009 exact original
fallible resource responsibilities, DI-010 scoped D reloan/ref projection, DI-011–013 only in their two-H
bounded known owner roles, DI-014 adopted five-root/three-field six-Change source, DI-019's *two-H*
payload read and the five-H payload investment
[M393 HOLD](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138373666) . The source
eligibility delta is **INTENTIONALLY EXTEND SOURCE ONLY** to the three ordered *all-live* original link
Changes, with zero new semantic memory rule. Older SurfaceDraft1/1.1 and DI-001/006/007 are
historical/experimental clues and do not grant general field, loan, member or owner syntax. DEFER general
owner edges, five-H LiveTail, automatic membership proof, full delete+append, module/private
representation enforcement, dynamic heap graph, generic allocator, concurrency, FFI/ABI and all source
categories outside this precise original-root profile. Do not construe history or a Draft PR as normative.
Product Value Strategy §1.1 human UB audit-locality difference versus well-factored C and practical Rust
safe facade remains UNMEASURED; Product GO #624 PAUSED, H1 #268 HOLD.


### 3.2b.7 Draft 17.37 C774 / C785 — one postfree cached-tail read continuation

**SOURCE-ONLY when adopted CURRENT_SPEC selects Draft17.37; no new core authority.** This is an optional *third* exact success-path source alternative to the existing §3.2b.3 (six-Change) and §3.2b.6 (exact9 all-five-live) profiles for the **same** completed four-field H, same five statically nested `try_allocate_one<Node>()` sites and same genuine original src/A/B/C/dst allocation regions/roots/owner/domain identities. This selected source alternative does not retroactively amend the old6 or exact9 witnesses, their positive source text or the five allocation-failure arms. It selects **one finite ordered normal source continuation**, not a generic permission for arbitrary early EndRoot or borrowed graph walks.

**Required prefix and preconditions:** Begin with the entire genuine exact9 success-side source of §3.2b.6: six setup changes and then the three link Changes `B.next Some(C)→None`, `A.prev Some(C)→Some(B)`, `C.prev Some(B)→None`, with authentic Copy old results and per-field Change/Reset/ValueFact and occurrence boundaries. Before any lifetime-ending operation, all temporary ref/loan scopes from the nine Changes have ended. A and B remain connected as `src.child=Some(A), A.next=Some(B), B.prev=Some(A), B.next=None, A.prev=Some(B)`; C has `next=None,prev=None,child=None` and is not a member but is **still** a live independent original; dst remains empty. Exactly five Allocation/Domain original obligations remain, each uniquely owned and not inferred from link pointers. No reentrancy, concurrent writer or callback can observe the next bounded source interval.

**Exact finite source-shaped continuation (insertion/replacement, not a standalone program):** In the existing fifth `Some(bundle_dst)` all-success block, after the exact ninth `let old_C_prev_unlink = loan_read(life_C) {...};` statement and before the old terminal `let empty_dst` cleanup, perform these blocks. Then execute the **unchanged** original `dst,B,A,src` terminal cleanup blocks in their existing order. Delete the old *terminal C cleanup block* because it has already executed **once earlier**, not because the owner is dropped. Every prior allocation-None arm and every statement in the original first nine Changes is unchanged.

~~~newlang
let early_empty_C = loan_exclusive_read(life_C) { |ending_C_early|
    destroy(ptr_C, ending_C_early)
};
let early_full_C = erase_slot<Node>(early_empty_C);
finalize_domain(life_C);
deallocate(allocation_C, early_full_C);

// This must be a NEW read of the ACTUAL CURRENT A.prev AFTER C was freed,
// not old_A_prev_unlink, a pre-free snapshot, ptr_B or expected host bits.
let cached_tail_after_C = loan_read(life_A) { |stable_A_cached|
    let a_reader = ref_from_ptr(read, ptr_A, stable_A_cached);
    read(a_reader@prev)
};

// One exhaustive ordinary Copy Option match; no hidden owner or nonCopy phi.
// In Some, the ptr is the actual copied A.prev payload, not a host fixture.
// Only the true original B's still-live D_B can license reborrow.
match cached_tail_after_C {
    None => {
        unit
    },
    Some(actual_tail_ptr) => {
        let observed_B_next = loan_read(life_B) { |stable_B_cached|
            let b_reader =
                ref_from_ptr(read, actual_tail_ptr, stable_B_cached);
            read(b_reader@next)
        };
        // observed_B_next is the genuine current B.next Copy (expected None).
        // Its source semantics, not a hardcoded C value, determine the read.
        unit
    },
};

// Existing terminal blocks for dst, B, A, src follow once each.
// The old terminal C cleanup is NOT repeated.
~~~

**Exact semantic obligations, independent of any current compiler implementation:**
1. **C ends once with its original authority**: at the moment of `destroy` there is no active C-dependent ref/loan/Some occurrence-dependent capability that blocks EndRoot. The exclusive operation-specific `ending_C_early` proves the **same D_C** as the live root, not D_B/D_A; `erase_slot` recovers only C's exact original full raw occupancy after EndRoot; `finalize_domain(life_C)` and `deallocate(allocation_C,early_full_C)` each consume exactly the original C authority. Its root O_C/incarnation/Backing live relation ends; no later C ref/loan is allowed. Old copied `Some(ptr_C)` tokens may exist but confer no authority, and a native emitter/observer must **not evaluate dangling pointer values or C fields after deallocation**.
2. **A remains live and current**: use a new ordinary read scoped to **original D_A**, rooted at current O_A/incarnation/Backing/Allocation with the true declared `prev` projection. `read(a_reader@prev)` must copy the *post-ninth current* `Some(ptr_B)` value package, whose source-certified `Some` occurrence was made fresh at the eighth Change. Earlier `Some(C)` Copy or value-fact IDs are not substitutes. Loan-result forwarding is legal only if the actual copied `Option<ptr<Node>>` has no incompatible scope/semantic dependency; `Deps(copy(V))=Deps(V)`, no laundering to `Known`. The copied Option preserves its actual value and pointer provenance, but does **not** carry the field's conditional-`Some` occurrence identity or any occurrence-dependent borrowed-reference authority into the Copy local or match arm.
3. **B is independently live**: the single `Some(actual_tail_ptr)` arm binds the true current pointer from `A.prev`; its Copy tag and provenance do **not** grant B liveness, Domain, Allocation, membership, or exclusive permission. Safe `ref_from_ptr(read,actual_tail_ptr,stable_B_cached)` must separately prove the selected pointer denotes **the genuine current live original B** (same O_B/R_B/incarnation, bounds/access) and the stability evidence refers to **B's own original D_B**. Only then may `read(b_reader@next)` fetch the **actual current B.next=Option<ptr<Node>>::None**; no synthetic host constant, read from freed C, or arbitrary `ptr@field` source. All B refs and stability scopes end within this Some arm.
4. **Exhaustive matching and normal-state join**: the `None` arm does not attempt any B reloan/read; both arms normally return `unit` and leave precisely the same surviving four nonCopy original owner/Domain bindings available. No source-visible safe interpretation of arbitrary membership is introduced; after the match all A/B/dst/src refs are closed, and the existing four original terminal frees run once each. A malformed/Unknown pointer-world or unsound dependency join fails closed; a source-only positive cannot manufacture a proof from the expected runtime `Some(B)` label. The checked-coverage route is finite, not a general borrowed-match/graph traversal authorization.

**Failure and release conservation:** The original five nested allocation sites and every earlier failure arm are byte-for-byte unchanged. A failure at site #1/#2/#3/#4/#5 creates respectively 0/1/2/3/4 true originals and releases exactly those in the existing order, with no nine-Change or postfree continuation reached. All five succeed: nine real Changes while all five are live; early C terminal release counts **one**; normal cached read + complete Option match touches **only still-live A and B**, with no nonCopy transfer or new allocation; then exactly four original releases `dst,B,A,src`, total **five** unique lifetime ends/raw recoveries/domain finalizations/deallocations. No double release C, no host-only hidden cleanup, no fake `Storage_C` while C root remains occupied, and no new guest allocation failure world. Compilation-time OOM/rollback/no-clobber is an independent implementation obligation.

**Safety and policy negatives — predicted, NOT measured:**
- A stale saved `Some(ptr_C)` from pre-unlink A.prev/B.next, if used in a permitted reloan shape **after C EndRoot**, must fail §10.1 for ended root/Backing or missing current D_C stability. Merely preserving the Copy locator is not a live ref; an early **source-profile** rejection does not by itself prove the semantic UAF check, so future verification must report the actual first reached layer honestly.
- Wrong `D_A` offered to the actual B pointer, wrong original/incarnation/region or same-shaped foreign B, Copy ptr substituted for A/Domain, retained old Some-dependent ref over Change Reset, C ref surviving EndRoot, C raw recovery before destroy, duplicate/lost C or surviving owner, wrong 0–5 cleanup and incorrectly joined outstanding loan all reject or fail closed at their true source/semantic/proof layer.
- A stale-but-still-live nonmember pointer to C is an **application cached-tail policy** error, not necessarily UB. A compiler must not invent a membership graph proof just because all three link fields are present.
- A fake positive directly using existing `ptr_B`, a pre-free snapshot rather than post-free current `A.prev`, an observer that reads freed C/C fields or indeterminate post-free copied C pointer bits, or a C17 literal that bypasses the actual link load does **not** establish this positive profile.
- General adjacent node traversal, repeated read hops, arbitrary extra match/loop/owner recovery, early end of A/B, append dst, five-H `@payload` scalar reading, public safe API and FFI/concurrent callback are **not admitted** by this single closed candidate.

**Historical/no-foreclosure and implementation threshold:** KEEP DI-009–014 real original/failure/scoped ref/known two-H-only owner category and DI-020 exact9; KEEP M393 HOLD on five-H fourth scalar payload and DI-019's separate two-H H+T read source. INTENTIONALLY EXTEND **only the finite source admission** for C early terminal + authentic post-free A.prev Copy-read/exhaustive Some→real B/D_B link read with four survivor terminal releases. §§3/10–14/17.4/26/27 core ownership/lifetime/Change/current semantics unchanged. Unlike the existing five-heap all-live captured Change-only profile, the future checker/owned/C17 must validate an additional **read-only** ref/field/result/Option-match world after one root ended: existing captured traces authenticate writes and allocation matches, but no current H5 read-only match carrier is assumed. Only one **coherent** source-origin/captured-closure extension can be considered; if independent trusted issuer(s), general graph membership, arbitrary owner transfer/ABI, or unsafe cross-world borrowing becomes necessary, STOP/DEFER to Coordination. Retain exact old6/exact9 source and natural regressions. Future negative/OOM/strict C17 + GCC/Clang native physical observation must never inspect freed C; first compiler refusal is as yet NOT_RUN, as is any positive native behavior.

**Goal/evidence/alternatives/STOP and value risk:** Goal is to test a true lifetime-ending boundary while retaining legitimate access via an actually current cached tail. Evidence: selected and P-adopted exact9 original H graph + this independent semantic argument; **no source/CHECK/owned/C17/native proof for the proposed early-free/read yet**. Alternatives: unchanged exact9 (not enough to test post-free access), explicit original B direct read (cheaper but invalid substitute for actual cached pointer), well-factored C with encapsulated tail writer and sound Rust private-unsafe safe facade; defer generalized graph/owner/ABI, not proven necessary. Stop if the existing true original B/D_B provenance cannot be tied to the copied current Some payload, if scope/loan/EndRoot/current contradictions appear, if several new independently trusted authorization schemes or large maintenance costs are required, or if a one-read fixture produces no useful falsification path. Current source-only feasibility is not a Product GO or a proof of smaller author+ordinary-safe-caller audit/re-audit dependency closure. Product GO #624 PAUSED, H1 #268 HOLD.


### 3.2b.8 One cached-tail read while detached original C remains live

**PROPOSED / UNMERGED source-only alternative.** Upon adoption, this admits one continuation of the complete §3.2b.6 exact9 source in its fifth `Some(bundle_dst)` arm. It inherits the same single `main`, completed H, five allocation sites, distinct original backing regions, roots, Allocations and Domains, and all nine scoped Changes. All nine Change loans have closed. The final three Changes are `B.next: Some(C) → None`, `A.prev: Some(C) → Some(B)`, and `C.prev: Some(B) → None`. At that point `src.child=Some(A)`, `A.next=Some(B)`, `B.prev=Some(A)`, and the new current cache is `A.prev=Some(B)`. Original C is isolated, live and outside this list. The original caller retains C's Allocation and Domain. `dst` remains empty. The finite source has no intervening write, reentrancy or publication.

In the exact §3.2b.6 source, insert these statements immediately after `let old_C_prev_unlink = loan_read(life_C) {...};` and before `let empty_dst = loan_exclusive_read(life_dst) {...};`.

~~~newlang
let cached_tail_while_C_live = loan_read(life_A) { |stable_A_cached|
    let a_reader = ref_from_ptr(read, ptr_A, stable_A_cached);
    read(a_reader@prev)
};
match cached_tail_while_C_live {
    None => {
        unit
    },
    Some(actual_tail_ptr) => {
        let observed_B_next = loan_read(life_B) { |stable_B_cached|
            let b_reader = ref_from_ptr(read, actual_tail_ptr, stable_B_cached);
            read(b_reader@next)
        };
        unit
    },
};
~~~

The first read uses original live A and its own `D_A` and authentic `prev` ProjectionId. The actual returned Copy is the post-ninth current `Option<ptr<Node>>`; it retains the value's provenance and existing dependencies under §§13.5a and 26.6–7. The Copy does not carry a field `Some` occurrence identity or occurrence-dependent reference authority. The A loan closes before the match. The `Some` binder is the actual Copy payload from that read. Under §10.1, safe `ref_from_ptr` must separately establish the matching current live original B, its backing region and incarnation, provable range/read access, and stability from its own original `D_B`. The second read is of B's actual current `next` projection (expected `None`) and the B loan ends inside `Some`. The `None` arm performs neither reloan nor second read. Both arms complete locally with `unit`, no escaping reference or loan, and the same §27.3 normal frame of five live originals and five available original Allocation/Domain pairs. A pointer value or tag confers no liveness, membership or owner authority.

Both normal completions continue directly into the existing exact9 terminal sequence `dst,C,B,A,src` once each. Each original is destroyed under its own exclusive ending loan, then `erase_slot` recovers its original full raw storage, its Domain is finalized, and its matching Allocation is consumed by deallocation. No original ends before the match completes. If allocation site 1, 2, 3, 4, or 5 fails, the existing arms release exactly `[]`, `[src]`, `[A,src]`, `[B,A,src]`, or `[C,B,A,src]`, respectively, without any link Change or observation. §3.2b.3, §3.2b.6 and §3.2b.7 keep their existing independent source alternatives. In §3.2b.7 C is fully released once before the first read and the four remaining owners discharge afterward in `dst,B,A,src` order.

**Boundaries and rejection.** Reject or fail closed at the first applicable layer for foreign/wrong original, backing, incarnation or Domain, an ended B, uncertain read provenance or current value, a stale occurrence-dependent reference, an escaping loan, an invalid normal-arm join, or missing, duplicated, or mismatched original cleanup. An old `Some(C)`, a substituted known `ptr_B`, a saved prior cache value, or a fabricated `Some(B)` does not establish this current read and match. A live C in the cache is a list-policy violation; attempting to reloan an ended root in an eligible source shape violates liveness. In the post-ending alternative, an old `Some(ptr_C)` Copy may remain as an inert source locator and confers no authority. The native emitter and observer must avoid evaluating dangling C pointer values or accessing C fields after deallocation. This selection grants no additional writes, traversal, `unchecked` source, reattach/append, new allocation, API/ABI, representation hiding, generalized owner/membership, or proof issuer. Compiler and native evidence for this candidate is a separate task.

### 3.2b.9 One shared writer for the two retained-live cache Changes

**PROPOSED / UNMERGED source-only alternative.** Upon independent review and protected-main adoption with `CURRENT_SPEC` selecting Draft17.40, this section admits one sibling of the complete direct retained-live source in §3.2b.8. The directly written alternatives in §§3.2b.3, 3.2b.6, 3.2b.7 and 3.2b.8 remain selected within their existing bounds.

**Exact source exception.** Use one physical input and one semantic compilation unit with the same completed four-field recursive nominal H and the same parameterless `main()->unit`. Immediately after H's declaration and before `main`, admit exactly one additional ordinary non-generic top-level function. This exception covers its placement, the exact `(ref<write,H>, ptr<H>) -> Option<ptr<H>>` signature, the sole normal tail expression shown below, including its formal-ref `@prev` projection as the operand of `replace`, and the two named direct call expressions specified below. The reference is ordinary and nonexclusive. The helper and parameter names are ordinary lexical names, and `Node` names the same H nominal as in the rest of the witness.

~~~newlang
fn replace_cached_tail(head: ref<write, Node>, tail: ptr<Node>) -> Option<ptr<Node>> {
    replace(head@prev, Option<ptr<Node>>::Some(tail))
}
~~~

Change only the tail expressions of the two existing scoped writes to original `A.prev` in the fifth allocation's `Some(bundle_dst)` arm. Keep each loan and checked write-ref acquisition at its original site. The setup call follows the `src.child` Change and precedes the `A.next` Change.

~~~newlang
let old_A_prev = loan_read(life_A) { |stable_A_prev|
    let w_A_prev = ref_from_ptr(write, ptr_A, stable_A_prev);
    replace_cached_tail(w_A_prev, ptr_C)
};
~~~

The detach call follows the clearing of `B.next` and precedes the clearing of `C.prev`.

~~~newlang
let old_A_prev_unlink = loan_read(life_A) { |stable_A_unlink|
    let w_A_unlink = ref_from_ptr(write, ptr_A, stable_A_unlink);
    replace_cached_tail(w_A_unlink, ptr_B)
};
~~~

These are the helper's only call sites. It executes once at each on the all-five-success path. Both invocations resolve to the single declared body. The other seven Changes remain the direct operations in §§3.2b.3 and 3.2b.6. The order of all nine is `src.child`, `A.prev`, `A.next`, `B.prev`, `B.next`, `C.prev`, `B.next`, `A.prev`, `C.prev`. `dst.child` remains `None`.

**Checked call, result and scope.** At each invocation, the enclosing original `D_A` read loan supplies stability. Checked `ref_from_ptr(write, ...)` supplies ordinary write access only with the actual current live A, original backing, provenance, valid representation, alignment and range under §10.1. Ordinary argument evaluation copies the acquired write ref with its scope and dependencies and copies the actual pointer to original C or B. The definition is checked using its formal referent. At each direct call, §§13.5b–c and 18.2–18.8 substitute the actual referent and value through the checked body. The existing mode-preserving projection resolves the same fixed child of original A by its opaque ProjectionId under §§3.2b.1 and 17.1. The sole caller-memory effect is one actual `Change+Reset` of that `prev` child under §§17.4 and 26.7. The Change preserves its root and fixed-child incarnations, original governing Domain and backing, as well as unaffected sibling and other-root facts. Reject a surviving dependency invalidated by the Change, including a dependency on an affected ancestor current-value fact. Unresolved overlap or provenance cannot discharge the checked obligations.

Change 2 returns the actual old `None` and installs `Some(ptr_C)` with a fresh conditional payload occurrence. Change 8 returns the actual old `Some(ptr_C)`, ends that occurrence, and installs `Some(ptr_B)` with another fresh occurrence. Each return carries the displaced `Option<ptr<H>>` Copy package, including its value provenance and dependencies, without conveying the field's ended occurrence identity or authority. The function exit and the enclosing A loan exit each check that the result and surviving caller state are compatible with that scope's end. The write ref and its projection stay within the loan. Each of the nine write scopes closes before the following action.

**Retained-live continuation and six worlds.** Execute the existing §3.2b.8 read, exhaustive match and cleanup. A fresh loan under original `D_A` reads the actual current `A.prev` after all nine Changes. That loan closes before the match. Reacquisition in the Some arm uses the actual copied binder and separately checks the live original B, its backing, range, read access and provenance under its own original `D_B`. The Some arm reads B's actual current `next`, which is `None`, and closes the B loan. The None arm completes locally without reacquisition. Both normal arms preserve all five original Allocation and Domain obligations in `main`, with original C live through completion. A saved old value, substituted known pointer or fabricated tag cannot certify this actual read and match.

In each world, while any typed original occupies its backing, `main` retains its original Allocation and Domain and the obligation to recover the complete raw Storage. For each release, `destroy` under that original's own exclusive ending loan ends the typed root and yields its empty slot. After that loan closes, `erase_slot` on the empty slot recovers full-range Storage of the same original backing. Finalize its original Domain and deallocate using its matching Allocation and full Storage. Success performs these releases once each in `dst,C,B,A,src` order after the match. Allocation failures 1–5 release `[]`, `[src]`, `[A,src]`, `[B,A,src]`, or `[C,B,A,src]`, respectively, with zero helper calls, Changes or observations.

**Boundaries.** This finite form uses the ordinary function, loan, field, replacement and Option rules. Membership and cached-tail policy remain application obligations. Additional write sites, other caller shapes, owner transfer, callbacks, unchecked writes, generalized projected arguments, new issuers and interface or visibility changes remain outside this selection. Compiler CHECK, source-issued owned and native conformance for the alternative require separate evidence.

## 3.3 Storage

`Storage` は、liveな BackingRegion 内の
**現在 raw である byte range に対する affine occupancy claim** である。

性質:

- non-Copy
- non-Discardable
- exactly one BackingRegion identity に属する
- backing range を保持する
- backing range length は **1以上** である
- overlap する occupancy claim を同時に保持してはならない
- allocation 全体のownerではない
- mixed live/raw allocation 全体を表す一般ownerではない

`Storage` の存在はBackingRegion自体のdeallocation authorityを表さない。

`Storage` は raw occupancy **claim value** であり、
その claim が authorize する backing bytes 自体は `Storage` value の field/subobject ではない。

`ref<read, Storage>` / `ref<write, Storage>` は ordinary ref と同じ **place capability** である。
`Storage` だけに特別な current-value stability semantics を与えない。

従って lifetime-preserving `replace` によりそのplaceのcurrent `Storage` valueが変わった後も、
live ordinary refは同じplaceを参照し、新current valueを見る。

一方、そのclaimがauthorizeするraw backing bytes自体は `Storage` value のfield/subobjectではないため、
`ref<read, Storage>` がliveでもauthorized raw backing bytesをread-onlyにはしない。

あるprevious `Storage` current valueのrange / identityに基づいて得たproofやderived factは、
そのcurrent valueが変化すれば既存§13.5a / §17.4のcurrent-value fact ruleに従ってinvalidateされ、
必要なoperation entryで再証明しなければならない。

### split

概念的に:

```text
split(storage, k) -> (Storage, Storage)
```

とする。

元`storage`のrangeを:

```text
R = [base, base + n)
```

とすると、preconditionは:

```text
0 < k
k < n
```

であり、result `left` / `right` はexactly:

```text
range(left)  = [base,     base + k)
range(right) = [base + k, base + n)

storage_len(left)  = k
storage_len(right) = n - k
```

でなければならない。

従って:

- 元claimをconsumeする
- 両resultは元claimと同じ BackingRegion identityに属する
- 両resultは互いにdisjointである
- `range(left) ∪ range(right) = R`
- 元rangeのbyte responsibilityを欠落・複製しない

ことを要求する。

v0の`Storage`はnon-emptyなので、`k == 0` / `k == n` はvalid splitではない。
empty claimを生成してendpoint splitを表現してはならない。

非消費的な `substorage()` のようなAPIでoverlap claimを作ってはならない。

### merge

概念的に:

```text
merge(a: Storage, b: Storage) -> Storage
```

は少なくとも:

- same BackingRegion identity
- disjoint
- adjacent ranges
- union が contiguous

をpreconditionとし、
二つのclaimをconsumeしてunion rangeの一つのraw claimを返す。

`split` / `merge` は BackingRegion identity を変更しない。

full-range Storageを再構築できれば、
matching `Allocation` とともにsafe `deallocate`へ渡せる。

## 3.4 slot<T>

`slot<T>` は、liveな BackingRegion 内の
`T` 用の **definitely-empty typed occupancy claim** である。

性質:

- affine
- non-Copy
- non-Discardable
- exactly one BackingRegion identity / range に属する
- live `T` ではない
- `T` のobject lifetimeはまだ始まっていない

### Storage -> slot

conceptual conversion:

```text
into_slot<T>(storage: Storage) -> slot<T>
```

は少なくとも:

- range length が **exactly `sizeof(T)`** である
- required alignmentを満たす
- rangeがrawである

ことを要求する。

元 `Storage` claimをconsumeし、同じBackingRegion/rangeのtyped empty claimを返す。

larger raw rangeから`slot<T>`を作る場合は、先に`split`等で
exact `sizeof(T)` rangeの`Storage` fragmentを作らなければならない。
`into_slot<T>` 自体はunused tail bytesを暗黙に残したり別claimへ分解したりしない。

### slot -> Storage

```text
erase_slot<T>(slot: slot<T>) -> Storage
```

はsafe total operationとする。

`slot<T>` はlive objectを含まないことが型/claim上で保証されているため、
同じBackingRegion/rangeのraw `Storage` へ戻せる。

概念的遷移:

```text
Storage
  -> slot<T>
  -> initialize
  -> live lifetime-root T
  -> take / destroy
  -> slot<T>
  -> Storage
```

## 3.5 object incarnation

同じ machine address が再利用されても、
object lifetime が終了し再開した場合は別の **object incarnation** である。

例:

```text
address A
  incarnation #1
  lifetime ends
  incarnation #2
```

#1 を指していた pointer は、#2 の開始によって復活しない。

object incarnation は一つのlive BackingRegion / range上に存在する。

### object/root placement backing relation

各live lifetime root incarnation `O` はplace/state-ownedな **placement backing relation** を持つ。

conceptually:

```text
Placement(O) = (BackingRegion identity R, occupied byte range B)
```

これは「現在そのobject incarnationがどのbacking bytesを占有しているか」を表す。
semantic value `T` 自体の一部ではなく、`T`を別placeへtransferしても一緒にはtransferされない。

fixed subobjectのplacementはenclosing root placement + structural layout relationから導かれる。
conditional subobject occurrenceのplacementもcurrent root/structural stateから導かれ、
occurrence identityと同様にsource placeからvalue packageへtransferされない。

root lifetime startではdestination storage/locationからfresh placement relationを作る。
root lifetime endではsource placement relationを終了する。

したがって:

```text
take / consume-out:
    source Placement(O) does not enter returned/transferred ValuePackage

initialize / fresh destination:
    destination gets its own Placement(O2)
```

である。

一方、`T` のsemantic value package内部に含まれる:

- `Storage` BackingRegion/range claim
- `Allocation` authority
- `ptr` provenance
- hidden backing dependency

等はvalue-owned stateであり、通常のvalue transfer ruleに従う。
**objectのplacement backing** と **value内部がcarryするbacking-related state** を混同してはならない。

BackingRegion lifetimeが終了すれば、そのregion上のlive objectは存在できない。
safe deallocation pathではfull-range `Storage` requirementにより、
その前にlive occupancyをすべてrawへ戻す必要がある。

### same-or-disjoint live `T` referent invariant

**Provisional**

safe native semanticsで、同じstatic storable type `T` の二つのcurrent live object/subobject referentを同時に考える。

それらは:

```text
same object/place

    or

distinct objects with disjoint occupied byte ranges
```

のいずれかである。

safe native operationは、distinctでありながらbyte rangeが部分的にoverlapする
二つのlive `T` object incarnationを生成しない。

これはordinary aggregateのparent/child subobject等について
「すべてのtyped object rangeが互いにdisjoint」であることを意味しない。
ancestor/descendant containmentは存在し得る。
この規則が直接対象とするのは、同じ`T`としてsafe typed operationへ渡される二つのreferentである。

C compatibility / FFI / localized `unchecked` boundaryがtyped object validityを主張する場合も、
その結果をsafe `ref<...,T>`として扱うためにはこのabstract-machine invariantを満たさなければならない。
falseな主張に基づいてsafe typed operationを実行した場合はNewLang UBである。

このinvariantにより、§17.4のtyped `swap` は
distinctnessのためのgeneral integer/range proofを要求せずに定義できる。

## 3.6 lifetime root と occupancy claim

**Provisional**

`slot<T>` が持つ affine claim は、
単なる「未初期化bit」ではなく、
その typed place が現在emptyであり、
次の `T` root incarnationを開始できることを表す。

```text
slot<T>
    -- initialize -->
live lifetime-root T
    -- take -->
(T, slot<T>)
```

`initialize` は `slot<T>` claimをconsumeし、
そのunique occupancy responsibilityをlive object stateへ移す。

`take` はそのlive root incarnationを終了し、
semantic value `T` とempty occupancy claim `slot<T>` に戻す。

このclaim conservationはabstract-machine semanticsであり、
runtime objectごとのoccupancy bitを要求しない。

### dynamic-region responsibility conservation

Draft 17.3では、dynamic containerが個々の`Storage` / `slot<T>` tokenをsource-visibleに常時保持しなくても、
**責任そのものが消えたことにはならない**とする。

container / runtimeはconceptually、あるBackingRegion/root originに結び付いたuniqueなdynamic-region responsibility ownerの内部へ、
複数rangeのvacant/live responsibilityを封じてよい。
この内部partitionをcompilerがarbitrary dynamic initialized-index setとして展開・追跡することは要求しない。

steady-state metadataは、例えば:

```text
Vec: len
Ring: head, len
Hash table: bucket/control state
allocator: block/free metadata
```

によって現在のoperational occupancyを記述してよい。
ただし:

```text
metadata state != occupancy/lifetime authority
```

である。

metadataの変更だけで:

- vacant responsibilityを新しく作る
- live non-Discardable responsibilityを消す
- overlapping responsibilityを二重に作る
- full-range `Storage` authorityを復元する

ことはできない。

selected rangeのclaimをregion外へ出すprivileged transitionは、
region ownerが既に保持しているresponsibilityの一部をexactly once外へtransferする。
claimがoutstandingな間、region ownerはそのsame responsibilityを保有しているものとして重複利用してはならない。
claim return / `initialize` / `take` / `erase_slot`等のtransition後には、
対応するpost-state responsibilityをexactly once region ownerまたは別の明示的consumerへtransferする。

この規則はlinear receipt/tokenをsource-level core typeとして要求しない。
実装はscoped receipt、nonescaping helper、library-private authority value等を使用してよいが、
そのobservable semanticsはroot/origin-bound responsibility conservationを満たさなければならない。

### lifetime root

**lifetime root** は、enclosing live objectのlifetimeを壊さずに
自身のlifetimeを独立に終了できるobject incarnationである。

典型例:

- lexical local のcomplete object
- complete `slot<T>` から `initialize` されたobject
- container backing region中で、独立slotから個別にlifetime開始されたelement

lifetime rootではない典型例:

- live ordinary struct のfixed field
- live native array のelement
- enclosing rootの一部としてlifetimeを持つfixed subobject

fixed subobject のlifetimeは原則としてenclosing root lifetimeに従う。

したがってlive `Pair` の `pair.a` だけを `take` して
`Pair` をpartially-live stateにしてはならない。

root statusは `ptr<T>` のsource-level type parameterには含めない。
compilerが証明できない場合、root requirementを持つoperationには
`unchecked` が必要になり得る。
preconditionが実際にはfalseならNewLang UBである。

projected field ptr等についてcompilerがnon-rootであることを知っている場合は、
safe `take` / `destroy` を拒否する。

## 3.7 backing dependency

occupancy claim / live object は、そのbytesを提供する BackingRegion がliveであることを前提とする。

explicit `Allocation`-backed regionでは、
`Allocation` valueのsource locationではなく BackingRegion identity に関係付ける。

したがって `Allocation` authority 自体を別bindingへtransferしても、
既存の `Storage` / `slot` / live objectは有効なままである。

一方、compiler-managed lexical backingでは、
そのbacking extentをcompilerが知る。

そのregionから派生した:

- `Storage`
- `slot<T>`
- backing lifetime自体を要求するその他のaffine claim

をbacking extentの外へescapeさせてはならない。

このdependencyはsource-level lifetime parameterを要求せず、
hidden backing-scope dependencyとして追跡してよい。

`ptr<T>` は例外であり、backing extentを越えて保持できる。
BackingRegion終了後はdangling tokenになるだけであり、
safe dereference authorityにはならない。

scope-bound `ref` は従来どおりobject/lifetime stability ruleに従うため、
backing終了後までescapeできない。

## 3.8 fixed subobject incarnation

fixed-shape aggregate rootがliveである間、
そのfixed field / fixed native-array elementは
enclosing rootに従うsubobject incarnationを持つ。

lifetime-preserving whole-value `replace` / `store` は、
enclosing root incarnationとfixed subobject incarnationを維持したまま
current semantic valuesだけを更新する。

payload sum typeのconditional subobjectはこのruleの対象外とし、§26で別途定義する。

---

# 4. 型と値

**Provisional**

## 4.1 compile-time value properties

v0 では各型について少なくとも次の二つの compiler-known property を持つ。

```text
Copy:        yes / no
Discardable: yes / no
```

これらは trait / interface / runtime flag ではない。

compiler が type checking / availability analysis / operation applicability のために
compile-time に保持・計算する static metadata であり、
runtime object representation に property bit を埋め込まない。

したがって property metadata 自体について:

- runtime memory overhead: 0
- runtime CPU overhead: 0
- dynamic property check: なし

とする。

Copy value の実際の複製に必要な runtime cost は value representation と optimization に依存し、
property metadata の runtime costとは別である。

v0 では次の combination だけを許す。

| Copy | Discardable | 意味 |
|---|---|---|
| yes | yes | copy 可能、暗黙 discard 可能 |
| no | yes | affine、暗黙 discard 可能 |
| no | no | affine、normal exit までに明示的 consume / transfer が必要 |

次は許さない。

```text
Copy = yes
Discardable = no
```

すなわち invariant:

> **Copy => Discardable**

を持つ。

## 4.2 Copy

Copy な型の binding を value-use すると、
元 binding を Available のまま保持して value を複製する。

non-Copy な型の binding を value-useすると、
元 binding を consume して destination へ ownership / value responsibility を transfer する。

source-level explicit `move` keyword は v0 に存在しない。

## 4.3 Discardable

Discardable な値は、Available のまま normal scope exit に到達してもよい。

non-Discardable な non-Copy binding は、
すべての normal exit path で Available のまま残ってはならない。

normal exit までに、その値を:

- 別の value destination へ transfer
- consumer operation へ transfer
- whole-value consuming destructure
- explicit terminating / consuming operation

のいずれかにより consume する必要がある。

implicit destructor / automatic cleanup は存在しない。

`non-Discardable` は:

> correct resource cleanup protocol が実行されたこと

を証明する property ではない。

保証するのは:

> 値が normal control flow 上で暗黙に失われないこと

までである。

## 4.4 core type properties

v0 の core types は少なくとも次の property を持つ。

| type | Copy | Discardable |
|---|---:|---:|
| integer / `bool` / `byte` / `char` / `unit` | yes | yes |
| `addr` / `uintptr` | yes | yes |
| `ptr<T>` | yes | yes |
| `ref<read,T>` | yes | yes |
| `ref<write,T>` | yes | yes |
| `span<read,T>` | yes | yes |
| `span<write,T>` | yes | yes |
| `exclusive ref<...,T>` | no | yes |
| `Allocation` | no | no |
| `Storage` | no | no |
| `slot<T>` | no | no |
| `LifetimeDomain` | no | no |

ordinary ref / span は scope-bound capability だが Copy である。
copy された ref / span は同じ underlying authority と同じ scope dependency を共有する。

元ref / spanがsemantic dependencyを持つ場合、
copyされたref / spanも同じsemantic dependency descriptorを持つ。

`ref<write,T>` / `span<write,T>` は exclusive ではないため、Copy によって alias が増えても semantics と矛盾しない。

exclusive ref は duplicate できないため non-Copy。
ただし単に scope を終了して exclusive capability を使わないこと自体は許されるため Discardable とする。

`Allocation`, `Storage`, `slot<T>`, `LifetimeDomain` は
backing / occupancy / lifetime に関するaffine authorityまたはclaimを保持するため
non-Copy + non-Discardable とする。

## 4.5 structural derivation

ordinary aggregate type の既定 property は constituent value types から structural に導出する。

概念的に:

```text
Copy(S)
    = every constituent value type is Copy

Discardable(S)
    = every constituent value type is Discardable
```

例:

```text
struct Pair<A, B> {
    a: A
    b: B
}
```

なら:

```text
Copy(Pair<A,B>)
    = Copy(A) && Copy(B)

Discardable(Pair<A,B>)
    = Discardable(A) && Discardable(B)
```

native array についても概念的に:

```text
Copy(Array<T,N>)        = Copy(T)
Discardable(Array<T,N>) = Discardable(T)
```

とする。

将来 payload sum type を導入する場合も、
property はすべての possible payload constituent に対する conservative structural derivationを基本とする。
variant-sensitive runtime property tracking は行わない。

Draft 17.21の§16.3 bounded nominal headerは、completion前にはaggregate value typeとしての
`Copy(Header)` / `Discardable(Header)` queryを成立させない。
field set確定後にのみ本節のstructural derivationを行う。

ただし `ptr<Header>` のCopy / Discardableは§4.4の **ptr constructor自身のproperty** であり、
target nominalのCopy / Discardableを問い合わせない。
従って§16.3で許可するincomplete header targetから `ptr<Header>` typeを形成するために、
Headerのaggregate property completionを先に要求しない。

## 4.6 nominal property restriction

type definition は structural property から **能力を減らす方向だけ** restriction を追加できる。

概念構文:

```text
noncopy struct UniqueHandle {
    raw: u32
}

nondiscardable struct FileOwner {
    fd: i32
}
```

surface syntax は Provisional。

規則:

- `noncopy` は Copy を false にする。
- `nondiscardable` は Discardable を false にする。
- `Copy => Discardable` により `nondiscardable` type は自動的に non-Copy。
- field / constituent が non-Copy なのに nominal declaration で Copy を true にする positive override はない。
- field / constituent が non-Discardable なのに nominal declaration で Discardable を true にする positive override はない。
- custom Copy implementation / custom discard implementation は v0 に入れない。

conceptually:

```text
Discardable(S)
    = all_constituents_discardable
      && !declared_nondiscardable

Copy(S)
    = all_constituents_copy
      && !declared_noncopy
      && Discardable(S)
```

property restriction 自体は runtime representation を変更しない。

## 4.7 value-use

ordinary expression で binding を value として使用する場合:

- static type が Copy なら copy
- static type が non-Copy なら binding を consumeし、valueをdestinationへtransfer

とする。

例:

```text
let y = x
f(x)
return x;
break x;
continue(x);
```

は同じ value-use rule に従う。

generic `T` は Copy と仮定できないため、
generic definition-time checking では `T` の value-use を consuming use として扱う。

concrete instantiation が Copy 型であっても、
generic source program の availability requirement を後から緩めない。

## 4.8 generic property expressions

generic aggregate は property expression を保持してよい。

例:

```text
Pair<T,U>
```

について:

```text
Copy        = Copy(T) && Copy(U)
Discardable = Discardable(T) && Discardable(U)
```

concrete instantiation 時には concrete arguments から property を計算できる。

ただし generic body の definition-time checking では
unconstrained generic parameter の Copy / Discardable を仮定しない。

v0 は `T: Copy` / `T: Discardable` constraint syntax を導入しない。

## 4.9 unit

`unit` は payload を持たない ordinary singleton type / value である。

source spellingのexact ruleとして、`unit` は **distinguished core spelling** とする。

- type positionの `unit` はcore unit typeを表す。
- value expression positionの `unit` はcore singleton valueを表す。
- `unit` はordinary lexical lookupでshadowされるpredeclared bindingではない。
- ordinary lexical namespaceへexact spelling `unit` のnameを導入してはならない。
- 従ってordinary lexical binding / declarationは `unit` をshadowできない。

これはgeneral keyword-system redesignではない。
lexerは `unit` を他のwordと同じtoken classで表現してよく、
restrictionはsource-name admissibility / name resolutionで適用してよい。

§21.8の `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` structural reserved setとはcategoryが異なる。
それらはsource grammarの骨格を安定化するためordinary lexical namespaceから予約されるのに対し、
`unit` はcore singleton type/value identityを直接表すdistinguished spellingとして予約される。

field name / variant name等、ordinary lexical bindingを導入しないnominal/member namespaceのspellingまで
本ruleだけで一律に予約しない。
ただし、そのfield/payloadを受けるsource formが同名のfresh ordinary local bindingを導入する場合、
そのreceiver binding nameとしての `unit` は不受理となる。

「結果として情報を返さない」function / block / branch も `unit` を返すものとして扱う。

v0 では special `void` value type を必要としない。

---

# 5. 数値型

## 5.1 数値型family

v0 では少なくとも以下を持つ。

```text
i8 i16 i32 i64
u8 u16 u32 u64
m8 m16 m32 m64

usize
uintptr
```

- `iN`: two's complement signed integer
- `uN`: fixed-width non-negative scalar integer
- `mN`: true modulo `2^N` integer
- `usize`: target-sized non-negative **quantity scalar**
- `uintptr`: target-defined **numeric machine-address coordinate**

`usize` は少なくとも:

```text
size
length
count
index
byte offset
alignment
```

を表すためのcore quantity typeである。

`uintptr` は ordinary `addr` valueをlosslessにnumeric representationへ移すための型であり、
authority / provenance / BackingRegion identityを持たない。

`usize` と `uintptr` は、runtime representation / bit widthが同一targetでもdistinct nominal typeとする。
`uintptr` を `uN` / `usize` と同じgeneral-purpose unsigned integer familyとして扱わない。

`bool`, `byte`, `char` はこれらの数値型と別型とする。

## 5.1a `byte` = ordinary raw representation octet scalar

`byte` は integer family とは別のsemantic scalar typeであり、v0では:

```text
byte
    exactly 256 values
    Copy
    Discardable
    no arithmetic implied
```

とする。

v0 ordinary Storage target profileでは:

```text
one Storage byte = one 8-bit octet
```

とし、`byte` はその一つのoctet valueをsemantic valueとして表す。

従ってordinary storable `byte`について:

```text
sizeof(byte) == usize(1)
alignof(byte) == usize(1)
```

とする。

これはCのtarget-dependent `CHAR_BIT`をcoreへ輸入する規則ではない。
v0 native ordinary-memory profile自身をoctet-addressed memoryに限定する決定である。
future non-octet-addressed target supportはtarget-model extensionまたは別revisionで検討する。

`byte` valueはraw backing location、Storage claim、typed-object lifetime、ptr provenanceを表さない。
raw representation stateから`byte` valueを得る条件は§24で定義する。

## 5.2 ordinary scalar / quantity arithmetic

`iN` / `uN` の通常算術、および`usize`のquantity arithmeticは、
結果がその型の表現可能範囲に入ることを precondition とする。

precondition をコンパイラが証明できなければ compile error。
programmer が保証できる場合は `unchecked` を使用できる。

`usize` は v0 で少なくとも:

```text
usize + usize -> usize
usize - usize -> usize
usize * usize -> usize
usize / usize -> usize
usize % usize -> usize

usize == usize -> bool
usize != usize -> bool
usize <  usize -> bool
usize <= usize -> bool
usize >  usize -> bool
usize >= usize -> bool
```

を持つ。

`+` / `-` / `*` は数学的結果が`usize`で表現可能であることを要求する。
`/` / `%` は除数が0でないことを要求する。

shift / bitwise operationは`usize`のv0 core requirementとしない。

`uintptr`のbuilt-in algebraはこのordinary scalar ruleを継承せず、§9で別途定義する。

## 5.3 modular arithmetic

`mN` は v0 では少なくとも以下を total operation とする。

- `+`
- `-`
- unary `-`
- `*`
- `==`
- `!=`

division / remainder / ordering / shift / bitwise / rotation は v0 では原則として追加しない。

## 5.4 division / remainder

signed division:

```text
q = trunc_toward_zero(a / b)
```

remainder:

```text
a = q * b + r
|r| < |b|
```

`r` の符号は dividend に従う。

preconditions:

- division: `b != 0` かつ `!(a == MIN && b == -1)`
- remainder: `b != 0`

`MIN % -1 == 0` は defined とする。

unsigned `uN` および `usize` の division / remainder は:

```text
q = floor(a / b)
a = q * b + r
0 <= r < b
```

とし、preconditionは:

```text
b != 0
```

である。

## 5.5 shift

v0 の shift は `uN` のみに提供する。

- `uN << n`: high bits discard
- `uN >> n`: zero fill
- precondition: `n < N`

signed shift は v0 では提供しない。

`usize` / `uintptr` のshiftはDraft 17.2 closureでは提供しない。

## 5.6 conversion と reinterpretation

### value conversion

```text
T(x)
```

は数学的な値を保つ変換であり、`x` が `T` で表現可能であることを precondition とする。

`usize` / `uintptr` と他の数値型の間も、
ordinary value conversion `T(x)` を使用できる。
変換元の数学的値がdestination typeで表現可能であることがpreconditionである。

このexplicit value conversionは、`uintptr`でv0 coreが直接提供しないunusual numeric manipulationを
fixed-width `uN` 側で行うescape hatchとして使用してよい。
ただしinteger value conversionはptr provenance / Storage / BackingRegion identityを生成しない。

### `byte` / `u8` conversion

`byte` はinteger familyではないが、portable codecのために`u8`とのexplicit total value conversionを持つ。

```text
u8(b: byte) -> u8
byte(x: u8) -> byte
```

両conversionはbijectionであり、全256 valuesに対してtotalである。

conceptual source spellingはordinary explicit conversion formを使用する。

```text
let n = u8(b)
let b2 = byte(n)
```

このruleはimplicit numeric conversion、candidate ranking、bit reinterpretation、raw-memory accessを追加しない。
`byte`自体にarithmeticを追加するものでもない。

### bit reinterpretation

```text
reinterpret_bits<T>(x)
```

は same-width integer 間の bit pattern reinterpretation に限定する。

v0 では general transmute として使用しない。

---

# 6. 整数 literal

v0 では bare integer literal を expression としない。

例:

```text
i32(-2)
u8(255)
usize(3)
m32(10)
```

literal は数学的整数として解釈し、target type range に対して range-check する。

wrap / saturate / modulo は行わない。

`i32(-2)` の `-2` は「unary minus applied to 2」ではなく、typed literal construction として扱ってよい。
これにより signed minimum も自然に表現できる。

---

# 7. evaluation order

## 7.1 原則

value computation は source order で left-to-right に完全評価する。

```text
f(expr1, expr2, expr3)
```

は概念的に、

```text
v1 = eval(expr1)
v2 = eval(expr2)
v3 = eval(expr3)
call f(v1, v2, v3)
```

である。

各 operand の side effect / consume / ownership transfer / state transition は次 operand の評価より前に完了する。
## 7.2 memory value update

ordinary binding への reassignment は存在しない。

live object への memory value update operation は概念的に:

1. destination location / ref を評価
2. RHS value を評価
3. old semantic value を適切に処理
4. new semantic value を store

の順序とする。

old value を返さず失う `store` / overwrite と、
old value を caller へ返す `replace` の適用条件は §17.4 で定義する。

二つのlive place間のtyped semantic value exchangeである `swap` も§17.4で定義する。
`swap` は二つのdestination refをsource orderで評価した後、
observableなempty stateを作らない一つのsemantic transitionとして扱う。

## 7.3 composite expression

field / element は source order で評価する。

## 7.4 lazy control operation

`&&`, `||`, `if` は lazy / conditional operation とする。

`++` / `--` は v0 に入れない。

---

# 8. precondition / unchecked / assert

## 8.1 ordinary operation

operation は必要に応じて precondition を持つ。

programmer は control flow 等で precondition を成立させることを基本とする。
compiler が成立を確認できれば operation を使用できる。
確認できなければ compile error。

## 8.2 unchecked

compiler が precondition を確認できない場合でも、programmer が成立を保証できるなら `unchecked` により proof responsibility を引き受けられる。

`unchecked` operation の precondition violation は Debug / Release を問わず NewLang UB である。

Debug build では runtime で確認可能な unchecked precondition に diagnostic check を挿入してよい。
違反時は catch 不能な diagnostic trap で終了する。

Debug build がすべての UB を検出することは保証しない。

Release build では check を省略でき、compiler は precondition 成立を optimization に利用してよい。

### Draft 17.38 C832 — one contextual H read-root unchecked source (CURRENT_SPEC選択時の限定SOURCE採用)

既にsource-admittedなexact completed allocated H rootの
`ref_from_ptr(read,p,stable)` operationに限り、次の一つの
**operation-local contextual** source formを、CURRENT_SPECが本Draftを選択したbranchに限って認める。

~~~text
operation_local_unchecked_h_read_root :=
    'unchecked' 'ref_from_ptr'
    '(' 'read' ',' ptr_name ',' stable_ref_name ')'
~~~

`ptr_name` は現在の既存selected source profileに従うactual in-scope
`ptr<H>` ordinary lexical binding、`stable_ref_name` は
同一のactual original target-governing `LifetimeDomain`に対する
**existing live** ordinary `ref<read,LifetimeDomain>` bindingとする。
`read` は既存builtin read-modeであり、function argumentや
user-overloaded modeへのlookupではない。
このsource formは一つの既存read-ref acquisitionを修飾し、
`unchecked` scope/block、隣接する別operation、enclosing function、
`ref_from_ptr(write,...)`、ordinary calls、一般ptr/ref source等へは及ばない。
§10.1のconceptual two-argument exampleをactual H call syntaxとして
追加採用しない。

`unchecked` はこの **正確なtoken sequenceを含むexpression position** だけで
contextual introducerとなり、§21.8のordinary lexical namespaceに
global reserved nameを追加しない。`unchecked(x)` はこのsource formではなく
普通のordinary callであり、`fn unchecked(...)`、
`let unchecked = ...`、parameter名`unchecked`は、他の既存source要件を
満たすなら引き続き許容される。`unchecked` 直後の`ref_from_ptr`によって
このcontextual prefixを認識した場合、mode/arity/argument categoryが
不正な `unchecked ref_from_ptr(...)` はsource errorにし、
別のordinary callや無修飾core callへfallbackしない。
一方、単独のordinary `unchecked(...)` をmodifierとして奪わない。

このmodifierが引き受けるのは、当該operationの
**真だがcompilerが証明できない§10.1 precondition**の局所的な
human/author proof responsibilityだけである。falseならDebug/Release
両方でUB（既存§8.2）。実sourceでissuedされた元`ptr<H>`や
`LifetimeDomain`・`stable`・Backing/Allocation・loan/scopeは
作り出されず、必要なtyped operand、正しいread mode、必要な
current origin/provenance/target-domain relationの**真実性**、
permission、原物のnonCopy owner/cleanup、refsのnonescape、
hidden dependenciesとnormal state/effect ruleは弱めない。
明白にfalseだとcheckerが証明できるwrong root/D/ended rootや
structural missing/expired stabilityは、falseな`Known`を作る
shortcutとして受理しない。

compilerがpreconditionの一部をauthorへ委ねる場合、
その**exact source operation/spanとauthor-assumed condition**を、
通常のmachine-proved checked factと識別可能に保たなければならない。
元original/issuerを未存在から発行したり、source-issued unchecked
obligationを消してordinary safe provenanceとして洗い替えてはならない。
現在のchecker/owned/validator/C17がこれを正当に表せないなら
実装はfail closedし、別途source/TCB reviewへ戻す。
§20.3/.4のrequires body/ordinary safe API責任は不変。
本節はCURRENT_SPECが本Draftを選択したbranchに限るSOURCE文法であり、
true-but-unproved sourceの実CHECK/native成功や一般soundnessを宣言しない。

## 8.3 total checked API

予想される失敗は `Result`, `Option` 等の値として扱う。

`try_*` は operation を totalize し、failure を値として扱いたい場合に用いる。

## 8.4 assert

`assert(P)` は、

> programmer がこの地点で P が真であると宣言する

operation である。

P が false なら contract violation / NewLang UB である。

実行モード:

- `contracts=check`: P を評価し、false なら diagnostic trap
- `contracts=assume`: runtime check を省略でき、compiler は P を仮定する

assert expression は observable side effect を持ってはならない。

assert 自身も通常 operation の precondition に従う。

### fact propagation

assert から得た fact は textual expression ではなく value / memory-location version に紐づく。

依存する mutation / call / alias effect が発生した場合、fact は conservative に invalidate される。

---

# 9. addr / uintptr

## 9.1 addr

`addr` は nominal machine address value である。

`addr` は authority / provenance を持たない。

> **Address is not authority.**

v0 で少なくとも:

- `==`
- `!=`

を許可する。

`addr` 自体のordering / arithmeticは core primitive として必須にしない。

`addr -> uintptr` は explicit total lossless conversion とする。

`uintptr -> addr` は numeric address value だけを生成し、
provenance / authority / BackingRegion identityを生成しない。

## 9.2 uintptr = numeric address coordinate

`uintptr` はgeneral-purpose unsigned quantityではなく、
ordinary machine addressの **numeric coordinate** を表すnominal typeである。

v0では少なくとも:

```text
uintptr == uintptr -> bool
uintptr != uintptr -> bool

uintptr + usize -> uintptr
uintptr - usize -> uintptr

uintptr % usize -> usize
```

を持つ。

意味は:

```text
point + displacement -> point
point - displacement -> point
point mod period      -> quantity
```

である。

precondition:

```text
base + offset:
    mathematical resultがuintptrで表現可能

base - offset:
    offset <= base

base % period:
    period != 0
```

とする。

`uintptr % usize` のresultはperiod未満のquantityなので `usize` で返す。

Draft 17.2 v0 coreでは次を提供しない:

```text
uintptr + uintptr
uintptr - uintptr
uintptr * uintptr
uintptr / uintptr
uintptr / usize
uintptr shift
uintptr bitwise operations
```

特に`uintptr + uintptr`はordinary address-coordinate algebraに意味を持たない。

`uintptr - uintptr -> usize` のnumeric distanceもv0ではDeferredとする。
それはcommon BackingRegion / provenanceを証明せず、C pointer subtractionと同一視してはならないためである。

必要なlow-level codeは§5.6のexplicit value conversionで適切な`uN`へ移し、
ordinary integer arithmeticを明示的に使用できる。

## 9.3 ordinary-safe byte-coordinate coherence

ordinary-safe BackingRegion / Storageとしてcoreへ公開されるmemoryについて、
numeric address coordinateはbyte rangeとcoherentでなければならない。

Storage rangeのstart addressを `a` とし、
そのrange内のbyte displacement `k: usize` を考えると、
対応するbyte locationのnumeric coordinateはconceptually:

```text
uintptr(a) + k
```

である。

特にvalidな:

```text
(left, right) = split(storage, k)
```

について、split前start addressを `a0` とすると:

```text
uintptr(storage_addr(right))
    == uintptr(a0) + k
```

が成立する。

これはnumeric location relationであり、computed coordinateからStorage claimを生成する規則ではない。

ordinary alignmentについても、valid nonzero alignment `A: usize` に対して:

```text
aligned(a, A)
    iff
uintptr(a) % A == usize(0)
```

とする。

従って`alignof(T)`とallocator alignment計算は同じnumeric coordinate ruleへ従う。

このbyte-coordinate / alignment coherenceをordinary `addr` / `uintptr`として提供できないspecial backing/address modelは、
target/platform-specific extensionで扱う。

---

# 10. ptr<T>

`ptr<T>` は provenance-bearing typed persistent location token である。

abstract machine上では少なくとも:

- location / typed projection relation
- object incarnation relation
- originating BackingRegion identity / provenance

を必要な範囲で保持する。

性質:

- Copy
- Discardable
- persistent
- dangling になり得る
- misaligned / non-live location を指し得る
- dereference できない

Draft 17.21の§16.3 bounded recursive declarationでは、incomplete nominal header `H` を
**direct target type identity** として `ptr<H>` typeを形成してよい。
このtype formationは:

- `H` objectを作らない
- `ptr<H>` valueを作らない
- provenance / incarnation / backing relationを捏造しない
- future `H` incarnationへの予約を行わない
- `H` のlayoutやfield setを要求しない

というpure type-graph operationである。
ordinary ptr valueは従来どおりlive object/ref等のcanonical routeからのみ得られ、
safe ptr->refは本章のcurrent-liveness / provenance / stability ruleを満たさなければならない。

v0 では以下を提供しない。

- pointer arithmetic
- pointer subtraction
- pointer ordering
- one-past pointer
- `ptr<T>` 同士の semantic equality

address 比較が必要なら `addr(p)` を用いる。

## 10.1 ptr -> ref

`ptr<T>` から `ref` を生成する operation は、対象 object incarnation の current liveness と、ref の将来の lifetime stability の両方を必要とする。

少なくとも以下を precondition とする。

- valid provenance
- originating BackingRegion が現在live
- `ptr` が現在 live な `T` object incarnation を指す
- initialized / valid value representation
- required alignment
- sufficient range
- required read/write access
- 対象 incarnation がcurrent governing identity `D` に属する
- stability evidence が **同じ `D`** の継続を保証する
  - programmer-visible `LifetimeDomain` の場合はordinary domain refが同じ `D` を参照する
  - §13.7のimplicit local governing identityの場合はcompiler-managed hidden stability evidenceでよい
- 対象がconditional subobjectなら、そのspecific occurrenceがcurrentにliveであり、必要なsemantic dependencyを生成refへ付与できる
- 生成される `ref` のすべての use が、その stability evidence / semantic dependency の有効scope内にある

概念的には:

```text
ref_from_ptr(
    p: ptr<T>,
    stable: ref<read, LifetimeDomain>
) -> ref<read, T>
```

または write access を要求する対応 operation を想定する。

current liveness、metadata と object lifetime の対応、provenance 等を compiler が証明できなければ `unchecked` を使用できる。

ただし `unchecked` は、必要な stability evidence 自体を省略する機構ではない。

つまり v0 では、概念的な:

```text
unchecked ref_from_ptr(p)
```

ではなく、

```text
unchecked ref_from_ptr(p, stable)
```

の形を要求する。

上記の二引数形は、programmer-visible `LifetimeDomain` を用いる場合の代表形である。

**Draft 17.38 C832 contextual H read-root source (CURRENT_SPEC選択時の限定SOURCE):**
前記`unchecked ref_from_ptr(p, stable)` はstabilityが必須であることを
示した**概念例**であり、selected H sourceでの新しい
二引数`ref_from_ptr` overload/source productionを作らない。
modeを明示するactual H read-root sourceは従来どおり
`ref_from_ptr(read, p, stable)`であり、これを単一operation-localに
author-qualifiedとする構文だけを§8.2に
`unchecked ref_from_ptr(read, p, stable)`として、CURRENT_SPECが本Draftを選択したbranchに限って認める。
一般`ref_from_ptr(write,...)`へのunchecked拡張、stable省略、
未発行`ptr/Domain/owner`の生成を認めない。
target current lifetime/provenanceと本物のgoverning Dの関係を
compilerが証明できず実際に真なら、その**局所preconditionの証明責任**だけを
authorが引き受けられる。ただし実在のcorrect-D stability loanと
scope/permission/original ownerの必要条件は残り、author-assumed factを
machine-proved factとして無印の公開証拠へ流してはならない。
本Draftがreview済みmergeでprotected mainのCURRENT_SPECに選択されるまでは、この限定SOURCE規則は未採用である。

対象が§13.7のcompiler-managed implicit local governing identityに属することをcompilerが証明できる場合は、
そのlocalのimplicit lifetime-stability loanを、同じ意味の **hidden stability evidence** として用いてよい。
この場合、source programがmaterialized `LifetimeDomain` valueや
`ref<read,LifetimeDomain>` argumentを明示的に構築する必要はない。

ただしcompilerは少なくとも:

- ptrがそのcurrent live local incarnationを指す
- localのimplicit governing identityがcurrentである
- generated refの全useがそのlocal lifetime / hidden stability loan内に収まる

ことを証明しなければならない。

従って「`unchecked`でもstability evidenceを省略できない」という規則は、
**semantic evidence自体を省略できない**という意味であり、
§13.7のimplicit local evidenceまでprogrammer-visible argumentとしてmaterializeせよ、という意味ではない。

explicit domain-ref caseで生成された `ref` は `stable` に **scope-dependent** であり、
implicit-local caseでは対応するhidden stability loanにscope-dependentである。
いずれもdependency sourceより長生きしてはならない。

さらにconditional subobject等、root stabilityだけでは存在継続を保証できない対象では、型固有のsemantic dependencyを追加する。
`ref<read,LifetimeDomain>`だけでconditional payload occurrenceの継続まで保証されるわけではない。

### Draft 17.25 bounded explicit-domain write-root reloan source

Draft 17.24 §3.2の`explicit_domain_read_reloan`に加え、
**そのprofileで実際に開始済みのexact completed bounded recursive nominal
`H` lifetime rootだけ**について:

```text
explicit_domain_write_reloan
    := 'ref_from_ptr' '(' 'write' ',' ptr_name ',' stable_ref_name ')'
```

をclosed **Provisional** sourceとして採用する。
`write`はここでは選択されたbuiltin mode tokenであり、
arbitrary overload/callable/function matchingを追加しない。
`ptr_name`は既存actual-sourceの`ptr<H>` ordinary lexical binding、
`stable_ref_name`はexplicit current
`ref<read,LifetimeDomain>` bindingである。
`write`が証明できないときはreadへ自動fallbackしたり
read-only refを生成してあとからwriteへ増幅したりしない。

successでfresh ordinary `ref<write,H>`を作る条件は、
§10.1の**すべて**の前提に加えて、
`H`のactual occupied BackingRegionとpointer access evidenceが
**write access**を許すこと、governing identity Dとstableが一致すること、
current root incarnationとfull valid representation/current occupancy、
no blocking dependency conflictが成立すること。
`ref<read,LifetimeDomain>`はroot *stability*を証明するが
対象Hのwrite permissionを単独では供給しない。
返るrefはstable/domain-loanにscope-dependent、
必要なsemantic current-value/occurrence dependenciesを保持し、
scope外へ出せない。`ref<write,H>`は§11.2の**ordinary
(nonexclusive, nonunique, non-noalias)** capabilityであり、
rootのdestroy/take/end authorityではない。
一般`T`、ptr to subobject、unproven foreign backing、implicit
`ptr@field`やlayout-guessed writeを認めない。

§3.2の既存`ref_from_ptr(read,p,stable)`はread-onlyであり、
今回のfield writeへのshortcutとして再解釈しない。

## 10.2 ref -> ptr

`ref -> ptr` は safe total operation とする。

生成された `ptr` は ref scope を越えて保持できる。
元 object lifetime終了後、またはoriginating BackingRegion deallocation後はdanglingになり得る。

## 10.3 ptr -> ptr<U>

v0 では general `ptr<T> -> ptr<U>` conversion を提供しない。

typed location derivation が必要なら、型で定義された projection を用いる。
raw/untyped backing を typed object として使う場合は、`Storage -> slot<T> -> initialize` により
fresh object incarnation を開始し、`initialize` が返す `ptr<T>` を用いる。

### safe pre-lifetime ptr minting は行わない

ordinary safe v0 core は、`Storage` / `slot<T>` / `addr` から、
**まだ開始していない future `T` object incarnation** を指す `ptr<T>` を予約/mintする operation を提供しない。

したがって safe path では:

```text
Storage
  -> slot<T>
  -> initialize(value, domain)
  -> fresh live root incarnation O
  -> ptr<T> to O
```

の順序になる。

safe に生成済みの `ptr<T>` は、origin object lifetime end / BackingRegion end 後に
stale / dangling な non-live token として残り得る。
これは future incarnation への事前 token と同じではない。

platform / FFI / localized `unchecked` boundary は target-specific provenance rule に従って
raw location token を導入し得るが、その token は`ptr<T>`ではなく、future `T` incarnationの予約でもない。
raw location tokenは、そのlocationで将来`T` lifetimeが開始されること、そのfuture incarnation identity、
またはtyped semantic valueの存在を保証しない。

その token を safe `ref` へ変換するには、まずcurrent live typed incarnationが成立していなければならず、
通常どおり current liveness / provenance / governing-domain stability を証明しなければならない。

この boundary により、direct self-pointer / interior-pointer construction のためだけに
future-incarnation reservation semantics を core に追加しない。必要な library は、whole-object lifetime start 後の explicit fixup、logical handle / registry indirection、または localized `unchecked` implementation を用いる。

---

# 11. ref

`ref` は現在 dereference 可能な block-scoped capability である。

ordinary `ref<read,T>` / `ref<write,T>` は Copy + Discardable。
copy しても scope identity / scope dependency を越えた authority は生成されない。

最低限:

```text
ref<read, T>
ref<write, T>
```

を持つ。

## 11.1 scope

`ref` は scope-bound / non-escaping capability である。

v0 では少なくとも:

- return できない
- persistent field に保存できない
- global に保存できない
- escaping closure に capture できない

nested non-escaping block には渡せる。

### scope identity

compiler は各 scope-bound capability に、source から直接参照できない **scope identity** を関連付ける。

loan primitive によって生成された capability の scope identity は、その loan の non-escaping block extent に対応する。

ある scope-bound capability `A` が別の scope-bound capability `B` を使って派生された場合、`A` は `B` に scope-dependent である。

規則:

```text
A depends on B
    => every use of A occurs while B is live
```

依存関係は transitive である。

```text
A depends on B
B depends on C
    => A depends on C
```

compiler は、派生 capability を外側の binding へ持ち出す、block result として返す、またはその他の方法で派生元 capability より長生きさせる program を拒否しなければならない。

この規則は source-level lifetime parameter を要求しない。
v0 compiler は hidden scope identity / loan extent として追跡してよい。

### local object からの ref

通常 local object から生成された ref は、その local の implicit lifetime-stability loan に依存する。

したがって、その ref が live な間は local object の consume / transfer / destroy 等の conflicting lifetime-ending operation は行えない。

## 11.2 write != exclusive

`ref<write,T>` は mutation authority であり、exclusive ownership ではない。

複数の `ref<write,T>` が alias していてもよい。

したがって `ref<write,T>` だけから LLVM `noalias` 等を付与してはならない。

## 11.3 write != lifetime-root-ending authority

`ref<write,T>` は **lifetime root incarnation** を終了させる権限を持たない。

`destroy`, `take`, root move-out, reclaim, relocate 等、independently lifetime-ending rootを終了するoperationには別の lifetime-ending authority が必要である。

ただし、live rootの **型定義されたcurrent-value transition** に伴って、そのrootに従属するconditional subobject incarnationが開始・終了することはできる。

代表例はsum typeのvariant/payload transitionである。

```text
Option<T> root S
    Some payload P

replace(ref<write,Option<T>>, None)

S preserved
P ends
```

これはroot `S` のlifetime-ending operationではない。

従って:

> **write authority may change dependent subobject state, but does not end the enclosing lifetime root.**

とする。

## 11.4 write -> read authority weakening

ordinary capabilityについて:

```text
ref<write,T> -> ref<read,T>
```

はsafe total authority reductionとする。

source surfaceでは、callee parameter等の **既に選択済みのcontext** が
`ref<read,T>` を要求する場合に、`ref<write,T>` をbuilt-in contextual weakeningで使用してよい。

これは:

- implicit borrowではない
- user-defined/general implicit conversionではない
- function / associated candidate lookupを混ぜるranking ruleではない

とする。

candidate resolution後のparameter compatibilityとしてのみ適用する。

reverse:

```text
ref<read,T> -> ref<write,T>
```

は提供しない。

`exclusive ref` はnon-Copy authorityであるためこのordinary Copy-capability weakeningには含めず、
§12のexclusive reborrow ruleを使用する。

---

# 12. exclusive ref

`exclusive ref` は、その対象 location と overlap する他の live ref が存在しないことを保証する scope-bound capability である。

性質:

- non-Copy
- Discardable
- non-escaping
- block-scoped
- hidden scope identity を持つ

exclusive ref から、より短い scope の ordinary ref または exclusive ref を reborrow できる。

いずれの child reborrow も元 exclusive ref に scope-dependent である。

child ordinary/exclusive ref およびそこから transitively 派生した capability が live な間、
元 exclusive ref の conflicting use は suspended される。

概念的に:

```text
exclusive E0
    -> ordinary child O
        -> derived ref R

R live
    => O live
    => conflicting use of E0 unavailable
```

または:

```text
exclusive E0
    -> exclusive child E1

E1 live
    => conflicting use of E0 unavailable

E1 ends
    => E0 usable again
```

exclusive -> exclusive reborrow は、同じ lifetime-ending authority を複数の逐次 operation で安全に再利用するために用いる。

`exclusive` は `write` と独立した概念である。

## 12.1 call / primitive operand への exclusive reborrow

already-selected callee parameterまたはprimitive operandが、既存のtype / authority compatibility ruleの下で
`exclusive ref<mode,T>` を要求し、actual argumentがexisting exclusive-ref bindingである場合、
そのargument useは§18.2のordinary non-Copy consume / ownership transferではなく、
本節の **exclusive reborrow** を行う。

conceptually:

```text
caller:
    parent E0 : exclusive ref<mode,T>
        Available

call / primitive operation:
    E0
      -> child E1 : exclusive ref<mode,T>
           scope <= call / operation extent

while E1 live:
    conflicting use of E0 suspended

when E1 ends:
    E0 usable again
```

callee parameterまたはprimitive operandが見るauthorityはfresh child `E1` であり、
callerのparent binding `E0` のownership transferではない。

このruleは:

- existing exclusive authorityからのscope-shortening reborrowである
- ordinary value `T` からrefを作るimplicit borrowではない
- Copyではない
- general implicit conversionではない
- overload / candidate ranking ruleではない
- exclusive-ref用の新しいwrite->read等のweakening ruleを追加しない

とする。

type compatibilityはcandidate / primitive operation選択後に既存規則で判定する。
compatibleでないexclusive refを、このreborrow ruleだけを理由にparameter typeへ適合させてはならない。

一方、exclusive refをordinary valueとしてtransferする場合:

```text
let e2 = e1
```

は通常のnon-Copy value-useであり:

```text
e1 -> Consumed
e2 -> Available
```

となる。

同様に、`LifetimeDomain` / `Allocation` / `Storage` 等のnon-Copy authority valueをargumentとして渡す場合も、
その型に別の明示reborrow ruleが無い限り§18.2のordinary transferに従う。

代表的な逐次利用:

```text
loan exclusive read life as ending {
    take(p1, ending)
    take(p2, ending)
}
```

第一の`take`は`ending`自体をconsumeせず、operation-local child exclusive refを使用する。
そのchildは第一のoperation終了時に終了し、第二の`take`で同じparent `ending`から別のchildをreborrowできる。

このruleは`take` / `destroy`のlifetime-ending authority operandにも適用する。
各operation中にchild authorityがliveな間だけparentのconflicting useがsuspendされる。

---

# 13. LifetimeDomain

## 13.1 目的

`LifetimeDomain` は、explicitly managed object incarnation の lifetime-ending authority を表す。

性質:

- opaque
- non-Copy
- non-Discardable
- fresh domain identity を持つ
- address とは無関係

## 13.2 object と domain

explicitly managed live object incarnation は一つの governing lifetime domain に属する。

この **root governing-domain relation** は root incarnation 側の place/state-owned relation であり、
semantic `ValuePackage` の一部ではない。
`LifetimeDomain` identity/value 自体が semantic value の constituent として package に含まれる場合とは区別する。

object incarnation が lifetime を開始した時点で governing domain が定まり、その incarnation が終了するまで変更されない。

field / subobject は原則として enclosing object と同じ governing domain に属する。

`ptr<T>` の型には domain parameter を含めないが、abstract machine 上では、その `ptr` が由来する object incarnation と governing domain の関係を保持する。

同じ machine address が後に別 domain の新しい incarnation に再利用されても、古い `ptr` の governing-domain relation が新 incarnation へ付け替わることはない。

## 13.3 ordinary domain ref = stability evidence

```text
ref<read, LifetimeDomain>
```

は、

> その domain に属する現在 live な **lifetime-root incarnation** が、
> この domain ref の scope 中に終了しない

ことを保証する stability evidence として用いる。

safe `ref<T>` を `ptr<T>` から生成する場合、対象 incarnation の governing domain と **同じ domain** への live ordinary ref が必要である。

生成された target `ref<T>` は、その ordinary domain ref に scope-dependent である。

対象がconditional subobjectなら、root lifetime stabilityに加えて、そのspecific subobject occurrenceを保護するsemantic dependencyも必要である。

したがって:

```text
target ref live
    => corresponding domain ordinary ref live
```

が normative に成立しなければならない。

## 13.4 exclusive domain ref = lifetime-ending authority access

lifetime-root incarnation を終了させる operation は、

```text
exclusive ref<read, LifetimeDomain>
```

相当の authority を要求する。

必要なのは domain data への write ではなく、他の stability loan と共存しない exclusive access である。

さらに、その exclusive domain ref が参照する domain は、対象 object incarnation の governing domain と一致しなければならない。

したがって、domain `B` への exclusive authority を使って、domain `A` に属する object lifetime を終了させることはできない。

compiler がこの domain identity の一致を証明できない operation では `unchecked` が必要になり得るが、exclusive domain capability 自体を省略することはできない。

## 13.5 安全性の核心

lifetime-root incarnation `O` が domain `D` に属し、`O` またはそのroot-stable subobjectへのsafe ref `R` が `D` への stability evidence `S` から派生した場合:

```text
R live
  => R depends on S
  => S live
  => ordinary ref to D live
  => exclusive ref to D unavailable
  => root-lifetime-ending operation for O unavailable
  => O root lifetime cannot end
```

この implication chain は v0 の reference lifetime safety の核心である。

ここで保証されるのは lifetime stability であり、target object の alias exclusivity ではない。

## 13.5a semantic dependency / semantic value package

scope-bound capabilityは、place lifetimeだけでなく、
ある **semantic identity / state fact / subobject occurrence** に依存してよい。

compilerは概念的に:

```text
capability C
    semantic-depends-on F
```

というhidden dependency relationを追跡する。

dependencyはscope dependencyと同様にtransitiveである。

Draft 12ではhidden dependencyをtransient value-flow nodeだけのpropertyとはみなさない。
semantic valueはconceptually:

```text
SemanticValuePackage(V) {
    semantic_value: V
    scope_dependencies
    semantic_dependencies
    backing_dependencies
}
```

相当のpackageとして扱える。

これはruntime wrapperやper-object dependency tagを要求しない。
compiler / semantic IR上のghost metadataでよい。
またsource type systemへdependency parameterを追加するものでもない。

ordinary integer等の値は通常empty dependency setを持つ。
ref / span / exclusive ref / loan-derived capability / conditional payload ref / lexical backing由来claim等だけが
meaningful dependencyを持つことが多い。

semantic identity / authority / provenanceそのものはdependency setではなくsemantic value側の情報である。
例えば`LifetimeDomain` identityや`Storage`のBackingRegion/range claimはvalueとともにtransferされ、
「そのidentityを変更してはならない」というblocking relationだけをhidden dependencyで表す。

### value-flow propagation

hidden dependencyはvalue flowやmemory installationによってlaunderされてはならない。

少なくとも:

```text
Deps(copy(V))       = Deps(V)
Deps(transfer(V))   = Deps(V)
```

とする。

constructor / aggregate / wrapper / projection等では、
result semanticsに応じて:

```text
Deps(result)
    = inherited dependencies
      + newly introduced dependencies
```

を持ち得る。

scope-bound capabilityをaggregate等へ包める場合も、
wrapper一枚を介してdependencyを消してはならない。

function argument / result、local binding、memory placeのcurrent valueの間を移動しても同じである。

### current-value state / canonical structural state

live typed place `P` は、object/subobject incarnationとは別に
**current semantic value fact** を持つ。

ただしaggregate rootとstructural subplaceに
complete semantic valueを独立重複して保持するものとは考えない。

live lifetime rootごとに、abstract-machine上conceptually一つの:

```text
canonical structural current-state
```

がある。

例:

```text
struct S {
    a: A
    b: B
}

root s

CurrentState(s)
├── s.a
└── s.b
```

`CurrentValue(s)` は root node 自身のlocal semantic fragmentと
`CurrentValue(s.a)` / `CurrentValue(s.b)` 等のcurrent structural childrenから
compositionally決まる。

従ってparent aggregate current valueはchild valueを含むviewであるが、
parent nodeにchildrenのcomplete value/dependencyを第二のsource of truthとしてcopyしない。

各tracked structural place `P` にはconceptually:

```text
CurrentValueFact(P)
```

がある。

compiler-internal exact checkerでは、例えば:

```text
ValueFact {
    place: P
    identity: V
}
```

または:

```text
ValueStamp(P) = V
```

のようなfresh ghost identityとして表現してよい。

これはruntime version counter/tagを要求しない。

#### subplace update と ancestor current-value fact

structural subplace `P` のsemantic valueを変更すると、
`P`自身だけでなく、そのvalueをcompositionally含むancestor placeのcurrent semantic valueも変わる。

例えば:

```text
S
├── a
└── b
```

で:

```text
replace(S.a, new_a)
```

するとconceptually:

```text
Value(S.a): changes
Value(S):   changes
Value(S.b): preserved
```

となる。

known-disjoint siblingのcurrent-value factは維持する。

これは§13.5bの:

```text
Change(P) conflicts Value(Q)
    iff P and Q may semantically overlap
```

というabstract effect relationと整合する。

#### whole-value update

whole aggregate place `P` のreplace/store/swapでは、
P以下でsemantic valueが置き換わるstructural current-value factは更新される。

fixed field/subobjectの **place / lifetime incarnation** は既存ruleどおり維持できる。
current-value factがfreshになることとobject/subobject incarnationが終了することを混同しない。

### dependency ownership / structural current-value dependency

hidden dependencyは、それをcarryするsemantic subvalue/packageに属する。

known structural subvalueについては、dependencyをsmallest meaningful subvalueへ保持できる。

例えば:

```text
Holder
├── borrowed
└── count
```

で`borrowed`だけがshort-lived refをcarryするならconceptually:

```text
LocalDeps(Holder)          = {}
LocalDeps(Holder.borrowed) = { short dependency }
LocalDeps(Holder.count)    = {}
```

とできる。

aggregate全体のdependencyは:

```text
Deps(Holder subtree)
    = LocalDeps(Holder)
      ∪ Deps(Holder.borrowed)
      ∪ Deps(Holder.count)
```

のようにderiveできる。

descendant dependencyをparent nodeへ第二のindependent copyとして保持する必要はない。

これにより:

```text
store(holder.borrowed, None)
```

で`borrowed` subtreeだけのdependent packageを終了し、
`Holder` rootや`count`を維持できる。

field / payload等は既存のstructural place/projection identityを再利用する。

dynamic index / range / pointer-indirected graph等を精密に区別できない場合、
compilerはsoundなlarger place / may-set / `Unknown`へwidenしてよい。
一般heap shape analysisはv0 requirementではない。

### place-owned state と value-owned semantic package

installed current-stateには、semantic valueそのものとplace/lifetime側のstateが共存するが、
transfer時には区別する。

conceptually place-ownedなもの:

```text
PlaceId
lifetime-root incarnation
root placement backing relation (BackingRegion identity / occupied range)
root governing LifetimeDomain relation (DomainId)
fixed subobject place/incarnation relation
conditional occurrence identity
current-value fact identity
```

conceptually semantic-value-ownedなもの:

```text
visible semantic value
LifetimeDomain identity
Allocation authority
Storage BackingRegion/range claim
ptr provenance / location token state
hidden scope dependency
hidden semantic dependency
hidden backing dependency
```

後者はsemantic value packageとともにcopy/transfer/installされ得る。

前者はsource placeからvalueと一緒にtransferされない。

root placement backing relationは、valueが偶然あるBackingRegion上に置かれているという
place/state factであり、その事実だけを理由にsemantic `ValuePackage`へsource-placement dependencyを付けない。
`take` / consume-out / opaque relocation後のdestination placementはdestination側からfreshに決まる。

同様に root governing `LifetimeDomain` relation も source root incarnation 側のstateであり、
`take` / ordinary consume-out の result `ValuePackage`へextractしない。
fresh destination root は、その lifetime-start operation が指定/管理する domain から fresh governing relation を得る。
したがって `take` した `T` を別domainで `initialize` すること自体は、`T`内部のhidden dependency/authorityがそれを別途禁止しない限り、root governing relationのtransferとはみなさない。

opaque distinct relocationは例外であり、relocation semanticsが source governing `DomainId D` を読み、
destination fresh rootへ **同じ D とのfresh relation** を作る。これは root relation を ValuePackage に入れてtransferすることを意味しない。

ただしvalue内部のauthority/provenance/capabilityが独自にBackingRegionへ依存している場合、
そのvalue-owned backing state/dependencyは従来どおりpackageとともにtransferする。

特にsum payloadでは、old payload semantic valueはold sum packageとともにtransferできるが、
source placeのold payload occurrence identityそのものはtransferしない。
destinationへinstallされたconditional payloadはdestination側でfresh occurrenceを得る。

### current-value state liveness

memory placeのcurrent-value dependencyは、そのsemantic valueがplaceにinstallされている間liveである。

```text
replace(P, dependent_value)
use(P)
// no more reads
```

でlast useが終わっても、`P`にそのvalueがcurrent valueとして残っているならdependencyは残る。

current-value stateは少なくとも:

- another `replace` / `store`
- distinct-place `swap`
- `take` / `destroy`
- consume-out
- enclosing object/subobject lifetime end

等のsemantic transitionで終了・移動する。

transient capabilityのdependency livenessを将来NLL的に短縮できることと、
memoryに現在格納されているvalueの存在をlast-useで消せることは別である。

compiler IRがmemory SSA等で過去のversion/historyを保持しても、
abstract-machine上で各tracked structural placeにcurrentなのは一factだけである。
old current-value factはtransition後のcurrent factとして残存しない。


### lexical block result

lexical block resultがdependency-bearing valueを返す場合、
そのresult valueはdependencyを保持する。

```text
let x = {
    ...
    dependent_ref
}
```

はconceptually:

```text
Deps(x) = Deps(dependent_ref)
```

である。

ただしresultがblock exit後もsurviveし、そのdependency source scopeがblock exitで終了する場合は
後述のscope-exit compatibilityによりrejectする。

### control-flow join

複数のnormal control-flow edgeから同じvalue / current-value stateへjoinする場合、
visible stateだけでなくhidden dependencyも同じedge relationに従う。

normative modelは概念的なhidden SSA phi / block argumentまたはmemory-state phiである。

```text
r =
    if (cond) {
        ref_a        // depends on F_a
    } else {
        ref_b        // depends on F_b
    }

hidden:
    dep_r = phi(F_a, F_b)
```

memory current-value stateでも同様に:

```text
if (cond) {
    replace(P, a)
} else {
    replace(P, b)
}

post CurrentDeps(P) = phi(Deps(a), Deps(b))
```

とみなせる。

これはruntime phi/tagを要求しない。

compilerはsoundな近似として:

```text
MayDeps(P) = Deps(a) ∪ Deps(b)
```

等を使用してよい。

ただしunionはimplementation approximationであり、language semantics自体がpath correlationを失うことを意味しない。
terminator edgeはnormal result / normal-state joinには参加しない。

### loop-carried dependency / cyclic header state

`continue(values...)` がnext iterationのfresh loop parameter bindingsへvalueを渡す時、
各valueのhidden dependencyも同じcontrol-flow edgeを通る。

loopのlanguage reference semanticsは、initial entryから有限回のreachable continue edgeを経て
実際に到達し得るconcrete semantic states / package identities / dependency factsを意味する。
language semantics自体がpath correlationを失ったabstract stateへ置き換わるわけではない。

compilerはそのreachable-state集合を直接列挙する代わりに、
§27.5のconceptual loop-header abstract state `H` を用いてよい。
`H` は少なくとも:

- initial entry stateをsoundly含む
- `H`の任意のrepresented concrete header stateからreachable continue edgeを一回実行して得るsuccessor stateをsoundly含む

inductive post-fixpointでなければならない。

conceptually、抽象状態の包含を `⊑` と書けば:

```text
EntryState ⊑ H

for each statically reachable continue edge i:
    ContinueTransfer_i(H) ⊑ H
```

または同値に:

```text
Join(EntryState, ContinueTransfers(H)) ⊑ H
```

とみなせる。

このnotation / abstract domain / Join operator自体をcompiler representationとして固定しない。
exact least-fixpoint iterationをcompilerへ要求しない。
soundなstronger inductive post-fixpoint、finite may-set、`Unknown`、wideningを使用してよい。

ただし:

- first iterationのconcrete stateだけでbodyをcheckし、その結論をlater iterationへ無条件再利用してはならない
- widening / `Unknown`でpossible dependencyをemptyとして扱ってはならない
- safetyに必要なidentity/dependency correlationを失った場合、unsafe acceptではなくconservative reject / analysis-precision rejectionへ倒す

ものとする。

caller-visible / outer current-value stateをloop中に変更する場合も、
later iterationは一般にentry時のcurrent-value factへ戻らない。
そのstateはhidden loop-carried memory stateまたは上記のsound cyclic abstractionで扱う。

iterationごとにfresh semantic occurrence / value fact / package identityが生じる場合も、
symbolic header state / recursive block argumentとして表現できるため、
compilerがidentityのinfinite static setを列挙する必要はない。

### surviving dependency

operationまたはcontrol-flow edgeがdependency source fact `F` をinvalidateする場合、
そのoperation/edgeを越えて `F` に依存するsemantic value packageが **survive** するならconflictする。

conceptually:

```text
dependent package survives
    && transition/edge invalidates required fact
    => conflict
```

survivalには少なくとも以下を含む。

- function / block / callable resultとしてreturn/leaveする
- another binding / placeへtransferする
- `replace` / `take`のresultとして返す
- `swap`で相手placeへ移る
- caller-visible memoryのcurrent valueとして残る
- loop next iterationへ持ち越す

一方、dependent package自体が同じ **unobservable atomic semantic transition** で
unconditionally discarded / endedされ、transition後へ一切残らない場合、そのdependencyはsurviveしない。

このruleにより、old packageだけに含まれるdependencyについて:

```text
replace : old package returns      -> survives
store   : old package discarded    -> does not survive

take    : old package returns      -> survives
destroy : old package discarded    -> does not survive

swap    : both packages transfer   -> survive
```

という差を表せる。

incoming new valueや外部aliasに同じdependencyが存在しtransition後へsurviveする場合は、
old packageがdiscardされてもconflictは消えない。

### candidate post-state well-formedness

surviving-dependency ruleは、semantic checkerにおいて
candidate post-stateのwell-formednessとして同値に表現できる。

conceptually、state `S` がliveとみなすfact集合を:

```text
LiveFacts(S)
```

とする。

少なくとも:

```text
live scopes
live backing facts
current ValueFact(P)
current conditional OccurrenceFact(P)
```

等を含む。

semantic transition / control-flow edgeでcandidate post-state `S'` を構成した後、
そのstateにsurviveする全semantic value packageについて:

```text
Deps(all surviving packages) ⊆ LiveFacts(S')
```

でなければならない。

つまり:

```text
surviving package depends on F
F is absent from candidate post-state
    => reject
```

である。

これは§13.5aのsurviving-dependency ruleのreference formulationであり、
新しいsource-visible mechanismではない。

例えば:

```text
store(P, new)
```

ではold packageがcandidate post-stateへ存在しないため、
old packageだけがcarryしていたdependencyは検査対象としてsurviveしない。

一方:

```text
replace(P, new)
```

ではold packageがresultとしてcandidate post-stateへsurviveするため、
old `Value(P)` factへのdependencyが残るならrejectし得る。

同様に:

```text
take    -> old package survives
destroy -> old package does not survive
swap    -> both packages survive at the opposite places
```

となる。

実装はtransition前後のeffect/dependency conflictを直接検査してもよく、
candidate post-state invariantを直接検査してもよい。
両者は仕様上同じ合法性判定を与えなければならない。


### scope-exit compatibility

control-flow edgeでscope `S` が終了する時、
そのedge後もsurviveするsemantic value / current-value stateは `S` にscope-dependentであってはならない。

このruleは少なくとも:

- lexical block exit
- named function `return` / normal completion
- nonescaping callable invocation return / `leave`
- loop `continue`
- loop `break`

に共通して適用する。

例えばcallee-local refを一時的にcaller-visible placeへinstallしても、
callee-local scope終了前にそのdependent current-value stateを終了・復元できればよい。
callee return後まで残るならrejectする。

callback専用の「parameter refをmemoryへ保存してはならない」という別規則は導入しない。

### current-value identity dependency

`ref<read, LifetimeDomain>` をstability evidenceとして用いる場合、
そのcapabilityは単なるdomain storage placeではなく、
**現在保持されているdomain identity** にsemantic-dependentである。

従って、そのidentityまたはtransitively derived capabilityがtransition後へsurviveする間、
そのcurrent domain identityを変更・consumeするoperationはconflictする。

例として `State.domain` のcurrent domain identityに依存するcapabilityがsurviveするなら、
`State.domain`自体だけでなくenclosing `State` whole-value replace/store/swapも、
そのidentityをpreserveすると証明できない限り禁止される。

ただしdependent capabilityがdestroy/store等の同じatomic transition内でのみ存在し、
transition後へsurviveしない場合はsurviving-dependency ruleに従う。

### conditional occurrence dependency

sum typeのactive payload等、
current stateによって存在するconditional subobjectには
abstract-machine上の **occurrence identity** を与える。

payload ref等は:
```text
capability C
    occurrence-depends-on payload occurrence P
```

とできる。

`replace(payload_ref, new)` のようにpayload occurrence `P` を維持するoperationは共存できる。

一方、whole-sum transitionがold active payload occurrenceを終了する場合、
`P` に依存するpackageがtransition後へsurviveするならconflictする。

### ptr provenance != blocking dependency

persistent `ptr<T>` は:

- backing / location provenance
- originating object / payload occurrence relation

を保持し得る。

ただしptr valueを保持しているだけでは、
そのobject / payload occurrenceの終了を禁止するblocking semantic dependencyにはしない。

従ってpayload由来ptrが存在していてもwhole-sum transitionは可能であり、
old payload occurrence終了後そのptrはdanglingになる。

safe ptr->refでcurrent liveness / occurrenceを再証明した場合、
生成されたscope-bound refへ必要なsemantic dependencyを付与する。

> persistent provenance is not a blocking loan.

### transient dependency liveness

memory current-value stateではなくtransient value-flow nodeだけについて、
v0 compilerはまずlexical scopeを基準にdependencyをliveと扱ってよい。

```text
{
    let r = dependent_ref
    use(r)
} // transient dependency may end here

invalidate_parent()
```

last-use直後にtransient dependencyを短縮するnon-lexical analysisはv0必須ではない。
将来NLL的shorteningを導入してもsource semanticsを変更する必要はない。

## 13.5b place-relative semantic effect algebra

function / module boundaryでsemantic invalidationを扱うため、
compilerはeffect targetを **interface-relative structural place** として表現する。

これはsource-level effect typeではない。

### relative place

conceptual grammar:

```text
Place ::= Referent(ParameterValuePath) Projection*
        | Ambient(Symbol) Projection*
        | UnknownPlace

ParameterValuePath ::= Param(index) ValueField*

Projection ::= .field(ProjectionId)
             | .payload(VariantId)
```

`Referent(...)` はparameter value自身ではなく、
そのparameterまたはparameter内fieldが保持する ref / ptr / capability が指すplaceを表す。

Draft 10以降の`span<...,T>` parameterについては、`Referent(...)` が
そのspanがcoverするtyped contiguous interval全体を表してよい。
このrange-placeのcoarse effect semanticsは§25.12で定義する。

例:

```text
fn f(s: ref<write, State<T>>)

Referent(Param(0))
Referent(Param(0)).field(option)
```

wrapper内のcapabilityなら:

```text
struct Args<T> {
    target: ref<write,T>
}

Referent(Param(0).field(target))
```

と表せる。

parameter valueのlocal copy自体へのmutationはcaller-visible effectではないためsummary対象にしない。

### opaque projection identity

`ProjectionId` はsource-visible field nameである必要はない。

compilerはnominal aggregate projectionについて:

- projection identity
- parent/child containment relation
- known disjoint sibling relation
- projection result type / semantic categoryとして必要な最小情報

をopaque semantic metadataとして保持してよい。

v0ではこのmetadataをone semantic compilation unit内のcompiler stateとして持てばよい。

future module / separate compilationでtransportが必要になった場合も、
source-visible field nameやphysical field offset / layoutをsemantic APIとして公開する必要はない。

### structural boundary

relative placeは **interfaceから構造的に導出できるplace** だけを表す。

persistent ptr等を辿ったarbitrary graph traversal先がinterface-relativeに表現できない場合、
そのeffectは`UnknownPlace`または`Unknown` effectへwidenする。

v0はsummary precisionのためにgeneral heap reachability / shape analysisを導入しない。

### symbolic dependency atom

summary / call-site conflict checkingでは、semantic dependencyをconceptually:

```text
Dependency ::= Value(Place)
             | Occurrence(Place)
```

として抽象化できる。

`Value(P)` は P のcurrent semantic value / value identityが維持されることへのdependency。

body-local exact checkerではこれをconceptually:

```text
ValueFact(P, current-fact-identity)
```

として具体化してよい。

`Occurrence(P)` はconditional subobject occurrence P自体が継続して存在することへのdependency。

body-local exact checkerではこれをconceptually:

```text
OccurrenceFact(P, current-occurrence-identity)
```

として具体化してよい。

`Value(Place)` / `Occurrence(Place)` はfunction/callable summary用のabstract interface-relative formであり、
exact installed-state representationそのものを固定するものではない。

root lifetime stabilityは新しい`Root(...)` dependencyへ複製せず、
既存のscope dependency + `LifetimeDomain` mechanismで扱う。

### effect atom

function summaryの基本effect atomは:

```text
EffectAtom ::= Change(Place)
             | Reset(Place)
             | EndRoot(Place)
             | Unknown
```

とする。

#### Change(P)

Pのcurrent semantic valueを変更し得る。

P自身のobject/subobject incarnationを終了することまでは意味しない。

#### Reset(P)

P自身のincarnationを維持しながら、
Pの **strict conditional descendants** のoccurrenceを終了・再開始し得る。

従って`Reset(P)`は`Occurrence(P)`そのものとは直接conflictしない。

これは例えばpayload occurrence P 自身を維持したまま、
P のcurrent valueがnested sumを含むため、そのnested payload occurrenceだけが作り直されるcaseを表せる。

whole-sum replaceではsum place Sに対して:

```text
Change(S)
Reset(S)
```

を持ち、active payload occurrenceはSのstrict conditional descendantなのでinvalidateされる。

payload occurrence P 自身へのreplaceではPは維持されるが、
P内部にconditional descendantsがあればそれらはresetされ得るため:

```text
Change(P)
Reset(P)   // nested conditional descendants only
```

と表せる。

型上P以下にconditional subobjectが存在し得ないとcompiler-knownなら`Reset(P)`は省略してよい。

#### EndRoot(P)

Pのlifetime-root incarnationを終了し得る。

`take` / `destroy` / root consume-out等のlifetime-ending effectを表す。

#### Unknown

interface-relative structural place / effect kindへ十分に表現できないpotential invalidation。

preservation/disjointnessを別途証明できないlive semantic dependencyとはconflictする。

### conflict relation

以下のeffect/dependency conflict relationは、§13.5aのsurviving-dependency ruleに従い、
そのtransition / edgeを越えてsurviveするdependency occurrenceに対して適用する。
同じatomic transitionでdependent package自体がunconditionally discarded / endedされる場合、
そのpackageだけに含まれるdependencyはpost-transition blockerではない。

少なくとも:

```text
Change(P) conflicts Value(Q)
    iff P and Q may semantically overlap

Reset(P) conflicts Occurrence(Q)
    iff Q is a strict conditional descendant of P

EndRoot(P) conflicts dependency on Q
    iff Q's lifetime/state is contained in root P

Unknown conflicts live dependency
    unless preservation/disjointness is independently proved
```

とする。

`overlap` はsame placeだけでなくancestor/descendantを含む。
known-disjoint fixed sibling fieldsはoverlapしない。

`Reset` のcontainment testはdirectionalである。
inner sumをresetしてもouter payload occurrenceが維持されるcaseを許す。

### primitive effect inference

core operationから少なくとも:

```text
replace/store at P:
    Change(P)
    Reset(P) if P may contain conditional descendants

swap at P, Q:
    if P and Q are proven same place:
        no effect
    otherwise:
        Change(P)
        Reset(P) if P may contain conditional descendants
        Change(Q)
        Reset(Q) if Q may contain conditional descendants

payload-only replace at occurrence P:
    Change(P)
    Reset(P) only for conditional descendants strictly inside P

root take/destroy/consume-out at P:
    EndRoot(P)
```

相当をinferできる。

fixed sibling field mutationはそのfield placeだけを`Change`する。

### effect set / join

ordinary concrete summaryはeffect atomのfinite may-setでよい。

```text
Summary = finite set of EffectAtom
```

empty setはno caller-visible invalidation。

branch join / sequential compositionはいずれもmay-effect unionでよい。

```text
summary(if)      = summary(then) ∪ summary(else)
summary(a; b)    = summary(a) ∪ summary(b)
```

summaryはoperation orderingを保持しない。
local orderingに依存するsafetyはcallee bodyのstrict evaluation-order checkerで検査する。

### summary normalization

compilerはsemantic equivalenceを保つ範囲でsummaryをnormalize / compressしてよい。

`Reset(P)` は `Change(P)` をsubsumesしない。
`Value(P)` 系dependencyとのconflictを保持するため、value transitionが両方を起こし得る場合は両atomを残す。


例えば`EndRoot(P)`がP以下のより狭いlifetime/state invalidation effectをsubsumesすると判断できる場合、
artifactから冗長atomを省略してよい。

normalizationはsource semanticsではなくartifact optimizationである。

## 13.5c function / generic / callable semantic summary

### function boundary is not a dependency boundary

function / callable boundaryはhidden dependencyをerase / shorten / resetするboundaryではない。

known ordinary function callについて、v0のreference semanticsはconceptually:

```text
actual argument / referent relationをcallee bodyへsubstitute
    -> strict source evaluation orderでbody semanticsを適用
    -> caller-visible post-stateを得る
```

ものと同値である。

これはliteral source inliningをimplementationに要求しない。
compilerはsummary / typed IR / abstract interpretation / memoization等を使ってよい。

caller-visible mutable placeのcurrent semantic valueがcallee中で変化した場合、
そのpost-call current-value dependency / semantic identity relationもcallee body semanticsに従う。
function boundaryを越えたことだけを理由にdependency-free / identity-unknown-as-safeとしてはならない。

### post-current-value analysis

v0 specificationはgeneral source-visible / stable serialized `PostCurrentDeps` languageを定義しない。

implementationはconceptually:

```text
PreCurrentState(Place)
    -> callee body semantics
    -> PostCurrentState(Place)
```

を表す任意のcompiler-internal representationを使用してよい。

ただし少なくとも:

- source-order sequential writes
- same actual place passed to multiple formal parameters
- same-place `swap` no-op
- distinct `swap` simultaneous exchange
- branch / loop join
- scope-exit compatibility

をsource semanticsどおり扱わなければならない。

proofできないpost-stateをempty dependency / known identityとして扱ってはならない。
`Unknown` / may-set / conservative larger-place stateへwidenしてよい。

### call-site place substitution

callee summaryのrelative placeはactual argument / referent relationをsubstituteしてcaller contextへ写像する。

例:

```text
fn clear(x: ref<write,Option<T>>)
summary(clear) = {
    Change(Referent(Param(0))),
    Reset(Referent(Param(0)))
}
```

を:

```text
clear(field_ref(state, .option))
```

と呼ぶならcaller側では:

```text
Change(state.option)
Reset(state.option)
```

相当にsubstituteする。

actual argument place relationを十分に表現できない場合、そのatomは`Unknown`へwidenしてよい。

### ordinary function summary inference

ordinary known functionのsummaryは:

- core operation effects
- direct body effects
- known callee summaries after substitution

からinferする。

transitive call chainでも同じsubstitution + unionを用いる。

recursive SCCではfinite monotone abstract domain上のfixpointでよい。

### aliasing formal parameters

formal parameter summaryは互いにdisjointと仮定しない。

call siteでactual placeをsubstituteした後、
live dependencyとのoverlap / containmentを判定する。

同じactual placeが複数formal parameterへ渡されても同じruleを用いる。

### ambient effect

explicit parameterを通らないcaller-visible mutable rootを将来導入する場合:

```text
Ambient(Symbol)
```

をanchorとして使える。

ambient root identityを公開interfaceへ表せない場合は`Unknown`へwidenする。

### symbolic summary expression

nonescaping callable parameterまたはgeneric dependent callのように、
definition-timeにconcrete summaryが未確定なcall targetについて、
compilerはconceptually:

```text
SummaryVar ::= symbolic callee/callable summary variable

EffectExpr ::= Empty
             | EffectAtom
             | EffectExpr ∪ EffectExpr
             | Apply(SummaryVar, Substitution)
```

を扱ってよい。

これはsource-visible effect polymorphismではない。

`Apply` はsummaryが確定した時点でrelative place substitutionを行い、
通常のeffect atom / conflict ruleへ帰着する。

### generic dependent call

§21のdependent associated callでcalleeがinstantiation-timeまで未確定なら、
そのcall siteのeffect summaryだけでなく、caller-visible post-current-value state / dependency flowも
instantiation-timeまでsymbolic / deferredでよい。

live semantic dependencyとのcompatibility、scope-exit compatibility、
または後続safe operationに必要なsemantic identity / backing relationがdefinition-timeに決められない場合、
compilerは **deferred semantic compatibility obligation** を記録する。

instantiation-timeにassociated functionとbody/summaryを確定し、
substitution後に通常のconflict / post-state / scope-exit checkを行う。

このobligationは既存のinferred generic requirementsと同様に
artifact / diagnostics / IDEで追跡可能とする。

unknown post-stateをdependency-freeと仮定してはならない。

### nonescaping callable effect summary

nonescaping callable parameterごとにcompilerはconceptually:

```text
CallableSemanticSummary {
    effects: EffectExpr
    result_dependencies: DependencyExpr
}
```

相当を扱ってよい。

actual callable blockのbodyからeffectをinferし、
callee body内のcallable invocation siteへ`Apply(...)`する。

0..N回invocation可能でもmay-effect summary自体はunionでよい。

actual callableがcaller-visible current-value stateを変更する場合も、
invocation body semanticsからpost-stateを追跡する。0..N回でexact identity / correlationを保てない場合は
soundなmay-stateへwidenしてよい。invocation-local scopeに依存するstateをcallable return後へ残してはならない。

### callable result dependency

callable block resultがhidden dependency-bearing valueなら、
そのdependencyもinvocation resultへ流れなければならない。

definition-timeにresult dependencyがsymbolicな場合、conceptually:

```text
DependencyExpr ::= Empty
                 | Value(Place)
                 | Occurrence(Place)
                 | InputDeps(index)
                 | DependencyExpr ∪ DependencyExpr
                 | ApplyResultDeps(SummaryVar, Substitution)
```

程度のcompiler-internal expressionを用いてよい。

例えばidentity-like callable:

```text
{ |x| x }
```

ではresult dependencyは`InputDeps(0)`相当である。

caller/callee invocationでactual block parameter place/dependencyをsubstituteし、
result valueのhidden dependencyへ接続する。

### callback result compatibility

calleeがcallback resultを受け取った後にsemantic invalidationを行う場合、
result dependencyがconcreteでなければcompatibility checkをsymbolic obligationとして保持する。

actual callableが確定したcall siteでresult dependencyをsubstituteし、
subsequent `Change` / `Reset` / `EndRoot` と通常のconflict checkを行う。

従ってdependency-bearing callback resultをv0で一律禁止しない。

### callback ordering

summary expression自体はoperation orderを保持しない。

しかしcallee bodyではstrict source evaluation orderに従って:

```text
{
    let v = payload_ref
    block(v)
} // v dependency ends

reset(parent)
```

のようなsafe orderingと、dependency live中にresetするunsafe orderingを区別できる。

interprocedural sequence effect algebraはv0に導入しない。

### unknown / external call

summaryが無いcall / FFI / indirect target等は、
preservationを証明できない範囲で`Unknown`として扱う。

foreign function signature、calling convention identity、pointer type、aggregate parameter shape等の
**representation / ABI informationそれ自体はsemantic summaryではない**。
これらだけを根拠に、semantic non-mutation、location retentionの不在、callbackの同期性、
ordinary return / non-local transferの不在を仮定してはならない。

`Unknown`は「foreign / indirect codeなので何をしてもよい」というpermissionではない。
特に、既存のscope / lifetime ruleでは許されない:

- scope-bound `ref` / callable /その他 capability のescape
- raw out-locationやborrowed locationのcall return後retention
- call return後のasynchronous / retained callback invocation
- foreign unwind / longjmp等のnon-local control transfer
- lifetime / ownership authorityの暗黙transfer

を`Unknown`だけで正当化してはならない。
これらをv0またはfuture FFIで許す場合は、その挙動を表すexplicit foreign-boundary contract / privileged transitionを別途定義する。

function pointer / FFIをv0へ含める場合、そのsummary sourceまたはfallbackを別途定義する。
known / finite-known indirect targetをcompilerが追跡できる場合にbody-sensitive analysisを再利用することは妨げない。
完全にunknownなtargetは既存の`Unknown` precision boundaryへfallbackしてよい。

### public semantic contract

public functionのcompiler-generated semantic summaryはsource syntaxに現れなくても、
callerのwell-formednessを左右するsemantic interfaceの一部である。

summaryがより広いplace / stronger invalidationへwidenすると、
以前compileできたcallerがrejectされ得る。

従ってpublic functionのsummary wideningは **source-breaking changeになり得る**。

summary narrowingはdependency checker上callerを悪化させない。

compiler / docs / IDEはsummaryを可視化できることが望ましい。

v0ではsummaryをone semantic compilation unit内で再計算してよく、
stable module artifactへserializeする義務はない。

future module / separate compilationでtransportする場合は、
source-visible private field名ではなくopaque projection identity等のsemantic metadataを用いてよい。

### no general source-level effect system

v0はこのために:

- user-written `effects(...)`
- source-visible effect polymorphism
- general effect subtyping
- general heap reachability / shape effect language
- source-visible general post-current-value / relational state transformer language

を導入しない。

必要なのはcompiler-internal place-relative summary algebraとsymbolic substitutionである。

## 13.6 domain granularity

domain の粒度は library / abstraction policy である。

例:

- owner<T>: object 単位
- arena: arena 全体
- ring: ring 全体
- pool: pool 全体

coarse domain は unrelated object の lifetime end まで保守的に禁止し得るが、v0 では許容する。

## 13.7 implicit local lifetime authority

通常の lexical local binding に対して programmer が毎回 `LifetimeDomain` を明示する必要はない。

compiler は local object に必要な lifetime-ending authority と governing identity を implicit に管理してよい。

local から ref が作られる場合、compiler は ref の hidden scope dependency をその implicit stability loan に結び付ける。

local由来のpersistent `ptr<T>` から、そのlocalがcurrentにliveな間にsafe refを再取得する場合も、
§10.1に従い、このimplicit stability loanをcompiler-managed stability evidenceとして使用してよい。
これはptrだけからstabilityを推論する規則ではなく、compilerがptrのcurrent incarnationと
そのlocalのimplicit governing identityの一致を証明できる場合に限る。

local から ref が作られている間、その local を consume / transfer / destroy して lifetime を終了させる conflicting operation は禁止される。

## 13.8 loan scope と surface syntax

**Provisional**

loan acquisition の最終 surface syntax は Draft 12 でも固定しない。

core semantics として必要なのは:

- place から ordinary ref を loan する primitive
- place から exclusive ref を loan する primitive
- 生成 capability の scope を **exactly-once lexical block** に限定すること

loan body は ordinary 0..N callable block ではない。

概念的には:

```text
loan_read(life) { |stable|
    ...
}
```

の `{ ... }` 部分は一度だけ評価される lexical block であり、
block 内では outer non-Copy binding を通常の value-use 規則に従って consume できる。

function-shaped primitive か dedicated special form かは surface syntax の問題として保留する。
semantic 上は caller の place に loan state を作る compiler primitive である。

### Draft 17.18 bounded local-root source / result profile

Issue #108のNorth Star local-root scalar gateに限り、次のclosed source mappingを
**Provisional** として固定する。

```text
direct_local_read_loan
    := loan_read '(' local_name ')' loan_body

local_ptr_read_loan
    := loan_read_ptr '(' ptr_name ')' loan_body

ref_to_ptr
    := ptr_from_ref '(' ref_name ')'

loan_body
    := '{' '|' ref_name '|' block_item* [tail_expr] '}'
```

`block_item` / `tail_expr` のsequencingとnormal block resultは§19.1に従う。
`loan_body` の `|ref_name|` はloan-local capability binderであり、
このbodyを§19.2の0..N callable blockへ変換するものではない。
bodyはexactly once評価されるlexical blockである。

このbounded profileでは:

- `local_name` はcurrent live ordinary lexical local rootを指すsimple local binding nameに限定する。
  field/subobject projectionやgeneral place grammarを本profileへ追加しない。
- `ptr_name` はordinary local bindingに保持された `ptr<T>` に限定する。
  arbitrary ptr expressionを本profileへ追加しない。
- `ref_name` はそのloan body内だけで有効なfresh ordinary lexical binding nameである。
- `loan_read(local_name)` は§11.1 / §13.7のimplicit local stability loanを開始し、
  body内の `ref_name` を `ref<read,T>` とする。
- `ptr_from_ref(ref_name)` は§10.2のsafe total ref->ptr operationへ写像する。
  result `ptr<T>` はlocation/provenanceを保持するが、
  originating ref/loan scopeを存続させるblocking dependencyを自動的には持たない。
  他のscope / semantic / backing dependencyがresult semanticsとして存在する場合はそのまま保持する。
- `loan_read_ptr(ptr_name)` は§10.1のsafe ptr->ref operationを要求する。
  compilerはptr provenanceが指すcurrent `T` incarnationと、
  current live lexical local rootの§13.7 implicit governing identityが一致することを証明し、
  そのlocalのhidden stability loanをstability evidenceとして使わなければならない。
  ptrだけからstabilityを推論してはならない。
  required alignment / range / valid representation / read access /
  current conditional occurrence / additional semantic dependency等、§10.1のpreconditionは省略しない。
- Draft 17.18で固定したこのread profile自体はread-onlyである。
  Draft 17.19は下記の別bounded formとしてdirect lexical-local `u8` write loanだけを追加する。
  §10.1 / §11のwrite semantics自体は変更しない。

### Draft 17.19 bounded direct-local write source profile

Issue #113のstable-root mutation North Star gateに限り、次のclosed source mappingを
**Provisional** として固定する。

```text
direct_local_write_loan
    := loan_write '(' local_name ')' loan_body
```

`loan_body` は上記Draft 17.18 profileと同じexactly-once lexical body grammarを再利用する。

このbounded write profileでは:

- `local_name` はstatic typeがcore `u8` のcurrent live ordinary lexical local rootを指す
  simple local binding nameに限定する。
- field/subobject projection、arbitrary place expression、ptr operand、aggregate root、
  other typesは本profileへ追加しない。
- body binderはfresh ordinary lexical bindingで、static capabilityはexactly
  **ordinary `ref<write,u8>`** である。
- generated write refは§11.1どおりscope-bound / non-escapingであり、
  local rootの§13.7 implicit governing identityに対するcompiler-managed stability loanへ依存する。
- programmer-visible `LifetimeDomain` / Allocation / Storage / raw backingは要求しない。
- local rootに必要なordinary write accessが成立していなければこのsafe write loanは成立しない。
- `ref<write,u8>` は§11.2どおりexclusiveではない。
  capabilityの生成によってunique ownership、exclusive ref、lifetime-ending authority、
  LLVM `noalias`相当の保証を導入しない。
- same placeを指すordinary refsが他にliveでも、それだけでwrite loanやmutationを禁止しない。
  actual mutationの合法性は§13.5a / §13.5b / §17.4のexisting dependency/effect conflict ruleで判定する。
- Draft 17.19の `loan_write(local_name)` spellingはIssue #113のdirect-local bounded profileとして維持する。
  Draft 17.20は§17.1でregistered Pairのone-level fixed-fieldだけを別のclosed profileとして追加する。
  それ以外のricher operand/type profile、general/final write-loan syntax、same-spelling ordinary declarationとの
  language-wide parser/name policyは固定せず、profile外を本revisionだけでlanguage-invalidとは決めない。

#### loan normal-result forwarding

`loan_read` / `loan_read_ptr` / `loan_write` は、normal completionに関してvalue-producing expressionである。
bodyがnormal completionしてresult package `R` を生成した場合、conceptually次の順序で扱う。

```text
1. evaluate loan body exactly once and obtain R
2. check scope-exit compatibility for the ending loan scope
3. if incompatible: reject
4. end the generated ref / hidden stability loan
5. expose the unchanged R as the enclosing loan-expression result
6. only then continue outer value flow / receiving / use
```

step 2では、`R` だけでなくboundary後へsurviveするcurrent-value stateについても
§13.5aの通常のscope-exit compatibilityを適用する。

forwardingはdependency laundering boundaryではない。

```text
Deps(loan_normal_result) = Deps(R)
```

したがって:

- body resultがloan-bound `ref` 自体、またはending loan scopeへのscope dependencyを
  transitively保持するpackageならrejectする。
- `ptr_from_ref(r)` のresult `ptr<T>` は、§10.2および
  「persistent provenance is not a blocking loan」の規則に従い、
  ending loan scopeへのblocking dependencyが無ければforwardできる。
- crossingによってloanと無関係なdependencyを削除してはならない。
- resultのstatic typeだけを見てescape可否を決めてはならない。

forwardされたresultには通常のvalue-flow / receiving ruleを適用する。
write loanについても追加のscope-exit result categoryは存在しない。
body内mutation後のcurrent-value stateがending write-loan scopeに依存してsurviveする場合は、
step 2の既存scope-exit compatibilityがrejectするため、write専用post-state ruleを追加しない。

例えば:

```newlang
let p = loan_read(x) { |r|
    ptr_from_ref(r)
};
```

は、body resultがscope-exit compatibleである場合、
loan scope終了後にordinary `let` binding `p` が同じ `ptr<T>` packageを受け取る。
loan専用receiverや追加result/effect categoryは存在しない。

local-derived ptrからのreacquisitionは例えば:

```newlang
loan_read_ptr(p) { |r2|
    ...
}
```

と書く。
このformが成立するのは、`p` のprovenanceがcurrent live local incarnationを識別し、
§10.1 / §13.7のhidden stability evidenceをcompilerが構成できる間だけである。
originating local incarnation終了後は、persistent `p` 自体が保持可能でも
safe reacquisitionはrejectする。
reacquired `r2` がliveな間は、そのlocalをconsume / transfer / destroyする
conflicting lifetime-ending operationも既存ruleによりrejectする。

上記 `loan_read` / `loan_read_ptr` / `ptr_from_ref` spellingsは、
Issue #108のbounded product profileでのみsource meaningを固定する。
一般/final loan syntax、bounded profile外のwrite-loan spelling、general place/ptr operand grammar、
same-spelling ordinary declarationとのlanguage-wide parser/name policyは引き続きProvisionalであり、
profile外入力を本revisionだけでlanguage-invalidとは決めない。

Draft 10以降のdynamic-container span materializationも、§25.10に従い、
このexactly-once lexical loan-body mechanismを再利用してよい。
spanのために別種のescaping lifetime mechanismは追加しない。

---

# 14. initialize / take / destroy

## 14.1 initialize

conceptual primitive:

```text
initialize(
    slot<T>,
    value: T,
    ref<read, LifetimeDomain>
) -> ptr<T>
```

は `slot<T>` のempty occupancy claimを消費し、
同じ BackingRegion / range 上で
新しい **lifetime-root `T` object incarnation** を開始する。

ordinary-safe `initialize` はさらに、
destination BackingRegion / rangeが`T`のvalid representationを成立させるために必要な
target-defined write accessを持つことをpreconditionとする。
ordinary writable memory profileでは、これはdestinationへのordinary write permissionを意味する。
compilerがstoreを最適化で除去できる場合でも、このabstract-machine access preconditionを弱めてはならない。

このときdestination rootのfresh placement backing relationは、
consumeした`slot<T>`のBackingRegion identity / exact rangeから作る。
`value: T` がどのsource placementから来たかはdestination placementを決めない。

渡された ordinary domain ref が参照するdomainを、
そのincarnationの governing domainとして **fresh root-state relation** に記録する。
このrelationは `value: T` の ValuePackage から復元/継承するものではない。

lifetime開始自体は既存incarnationのlifetimeを終了させないため、
ordinary domain refでよい。

`slot<T>` のaffine claimは消滅するのではなく、
live root object stateへ移る。

返された `ptr<T>` はpersistent tokenであり、domain refより長生きしてよい。
後にそのptrからsafe refを生成するには、current incarnationのgoverning domainに対応する
新たなstability evidenceが必要である。

### future privileged / foreign lifetime-start extension point

ordinary safe v0 coreでは、`slot<T>`からtyped root lifetimeを開始するsource-visible operationは
引き続き本節の`initialize(slot<T>, value, domain)`だけである。

ただし本仕様は、future platform / FFI / localized `unchecked` extensionが、
`value: T`をordinary value-flowから受け取る代わりに、boundary contractによってdestination上に:

1. complete valid `T` representation
2. complete semantic `ValuePackage<T>`

が成立したことを保証し、同じfresh-root lifetime-start postconditionを確立することを禁止しない。
そのようなfuture transitionは少なくとも:

- destinationのunique empty occupancy responsibilityを消費する
- destination representationを成立させるために必要なtarget/platform access contractを満たす
- fresh root incarnation / placement / governing-domain relation / current-value factsを作る
- fixed / conditional structural stateをordinary lifetime-start semanticsに従ってfreshに作る
- lifetime-start完了後にのみ最初のsafe provenance-bearing `ptr<T>`を公開する

必要がある。

raw representation bytesだけから`Allocation` / `Storage` / `LifetimeDomain` identity、ptr provenance、
hidden dependencyその他のvalue-owned semantic authorityを推測/mintしてはならない。
必要な`ValuePackage`がtrivialでない型では、foreign contract / wrapperがそのsemanticsを別途成立させる必要がある。

partial raw byte writeはtyped lifetime-startではない。
foreign operationが一部bytesだけを書き換えて失敗した場合も、上記条件が成立しない限り`slot<T>`はsemanticにはemptyのままである。

このsubsectionはfuture extension pointのcompatibility reservationであり、Draft 17.1に新しいsource primitiveを追加しない。

## 14.2 take

conceptual transition:

```text
take(
    ptr<T>,
    exclusive ref<read, LifetimeDomain>
) -> (T, slot<T>)
```

第二argumentのexclusive domain refをexisting exclusive-ref bindingから渡す場合、
§12.1の **operation-local exclusive reborrow** を用いる。
callerのouter exclusive-ref bindingそのものはconsumeされず、
operation中だけconflicting useがsuspendされ、operation終了後に再びusableになる。

これはlifetime-ending authority requirementを弱めるものではない。
child exclusive refは、引き続きtarget rootのgoverning domainと同じdomainを参照しなければならない。

`take` は対象 **lifetime-root** object incarnationのlifetimeを終了し、

- old semantic value `T`
- 同じ BackingRegion / range のtyped placeに対する definitely-empty `slot<T>` claim

を返す。

source rootのplacement backing relationと governing-domain relationはroot lifetime endとともに終了し、
returned semantic value `T` へtransferされない。
返される`slot<T>`が同じBackingRegion/rangeのoccupancy responsibilityを引き継ぐ。

少なくとも以下をpreconditionとする。

- `ptr` が現在liveな `T` object incarnationを指す
- target incarnationがindependently lifetime-endingな **lifetime root** である
- そのincarnationのgoverning domainが `D`
- 渡されたexclusive domain refが **同じ `D`** を参照する
- source current semantic value `T` をordinary value-flowへ取り出すために必要な **ordinary read access** が成立する
  - explicit BackingRegion上のrootでは、そのsource backingがordinary read accessを許す
  - ptr tokenが保持するaccess evidenceもreadを許す
- target / overlapping stateの終了によりinvalidになるdependencyを持ち、かつ`take` result等としてtransition後へsurviveするconflicting capability/valueがない
- その他operationに必要なprovenance / representation条件が成立する

compilerがcurrent liveness / root status / domain correspondence等を証明できなければ
`unchecked` が必要になり得る。

ただし `unchecked` は必要なexclusive domain capabilityを省略する手段ではない。
またfalseなroot assumptionはUBである。

### compiler-managed local

ordinary lexical localのconsume-outでは、
compilerがimplicit lifetime root / storage claimを内部管理してよい。

source-level ordinary transfer:

```text
let y = x
f(x)
return x
```

でnon-Copy `x` をconsumeする場合も、
semanticにはsource root incarnationを終了してvalueをtransferする。

source storageをprogrammerへ返す必要がない場合、
empty claimはcompilerが内部的に処理してよい。

### explicit storage

explicit slot/storage managementでは、
`take` 後のempty claimを `slot<T>` としてsurface APIへ返せる。

これにより:

```text
slot<T>
  -> initialize
  -> live root T
  -> take
  -> slot<T>
```

がaffine claimを失わずに閉じる。

## 14.3 destroy

`destroy(p, ending)` の `ending` も `take` と同じく§12.1のoperation-local exclusive reborrowに従う。
existing outer exclusive-ref bindingをargumentとして使っても、そのouter binding自体はconsumeされない。

`destroy` はvisible value / occupancy semanticsとしてconceptually:

```text
(value, slot) = take(...)
discard(value)
return slot
```

である。

ただしdependency-survival checkingおよびaccess applicabilityでは、
`take`を独立に成立させた後に`discard`するliteral desugaringとはみなさず、
old semantic value packageを外部へ返さず終了させる **一つのdestroy transition** として扱う。

従ってordinary native `destroy` は、old `T` valueをcaller-visible ordinary valueとしてmaterializeしないことだけを理由に
§14.2のordinary read-access preconditionを継承しない。
write-only backing上のrootでも、lifetime-ending authorityその他の`destroy` preconditionを満たすなら
ordinary-safe `destroy` を許してよい。

ただしtarget/platform固有のbacking contractがlifetime end自体に追加accessを要求する場合は、そのcontractに従う。

従ってold value内部だけに存在し、destroy transition後へsurviveしないdependencyは、
そのold package自身の終了をblockしない。
外部alias / incoming state等に同じdependencyがsurviveする場合は通常どおりconflictする。

従ってstatic applicability condition:

```text
Discardable(T) == true
```

を要求する。

non-Discardable `T` のlifetimeを終了したい場合は `take` してvalueをcaller側で明示的に処理する。

automatic destructor / Drop protocolは導入しない。

## 14.4 fixed subobject を単独終了しない

live ordinary aggregateのfixed fieldやlive native array elementは、
原則としてindependent lifetime rootではない。

従って:

```text
take(ptr_to_field(pair, .a), ending)
```

によって:

```text
Pair live
a dead
b live
```

のようなordinary partially-live aggregate stateを作ることはsafe operationではできない。

partial construction / dynamic container occupancyは、
Storage / slot / §15のrooted dynamic-region responsibility mechanismで扱う。

## 14.5 LifetimeDomain transfer

`LifetimeDomain` の **value transfer** と **domain identity finalization** を分離する。

LifetimeDomain valueをnon-Copy transferしてもdomain identity自体は維持される。

例:

```text
let d2 = d1
```

では:

- source object incarnation `d1` はconsumeされる
- destination object incarnation `d2` に同じdomain identityがtransferされる
- そのidentityにgovernされるlive objectsはそのまま残ってよい

governing relationはLifetimeDomain valueのmachine addressではなくdomain identityに結び付く。

ただし source/current domain identityにvalue-dependentなordinary/exclusive capabilityがliveなら、
通常のdependency conflictによりtransferはできない。

## 14.6 LifetimeDomain finalization

domain identity自体を終了するexplicit operationを **finalization** と呼ぶ。

surface syntaxは未確定だが、conceptually:

```text
finalize_domain(domain: LifetimeDomain) -> unit
```

相当を想定する。

finalizationは少なくとも:

> そのdomain identityにgovernされるlive object incarnationが残っていない

ことをpreconditionとする。

さらに、そのdomain identityにsemantic-dependentなcapabilityがliveであってはならない。

`LifetimeDomain` はnon-Discardableなので、
domain identityを暗黙discardしてfinalizationを迂回することはできない。

value transferだけではfinalization preconditionを要求しない。

dynamic containerではmetadataに基づくlocalized `unchecked` が必要になり得る。

---

# 15. dynamic partial initialization / dynamic region responsibility

v0 は dynamic-index partial initialization / occupancy を
language core のper-element stateとして追跡しない。

方針:

> container metadata はsteady-stateのoperational occupancyを記述する。  
> authority / responsibilityは、BackingRegion/root originに結び付いたownerからtransferされる。  
> metadata自体はauthorityをmint / eraseしない。

例:

- Vec の `len`
- Ring の `head` / `len`
- Hash table bucket / control state
- allocator free-list / block metadata

`cell<T>` のようなper-element runtime occupancy bitを持つcore abstractionはv0に入れない。
compilerがarbitrary dynamic initialized-index setをtype stateとして保持することも要求しない。

## 15.1 rooted dynamic claim transfer

Hash tableやallocatorのようにempty/live subrangesがdynamicに散在する場合、
各rangeについてsource-level `slot<T>` / `Storage` valueを永続的に保持することは要求しない。

代わりにcontainer / runtimeはconceptually、BackingRegion/root originに結び付いた
**dynamic-region responsibility owner** の内部へvacant/live responsibilityを封じてよい。
このownerはsource-visible `SealedRegion<T>`等の特定型である必要はない。

selected locationのclaimを外へ出すprivileged operationは、conceptually:

```text
region owns vacant responsibility Q
    -> scoped vacant claim Q
       + region state in which Q is suspended/outstanding

region owns live T responsibility Q
    -> scoped live claim Q
       + region state in which Q is suspended/outstanding
```

という **transfer** である。

privileged boundaryがmetadataから確認するのは:

- selected locationがcontainer invariant上vacant/liveのどちらであるべきか
- root / range / alignment / layout等が期待状態と一致するか

である。
metadataはclaim authorityのoriginではない。
実状態とmetadata invariantが一致しないのにprivileged boundaryがclaimを公開した場合はNewLang UBである。

claimがregion外にある間:

- 同じresponsibilityからoverlapping claimを再生成してはならない
- region teardown / whole-storage returnでそのresponsibilityを無視してはならない
- live responsibilityがnon-Discardableならmetadata変更だけで消してはならない

claimはexisting lifecycle operationへ接続する。

```text
vacant responsibility
    -> slot<T>
    -> initialize
    -> live T responsibility

live T responsibility
    -> take
    -> value T + slot<T>
    -> erase_slot
    -> vacant responsibility
```

operation後のresponsibilityはregion ownerへ返すか、別の明示的consumerへtransferする。

exact source spellingはProvisionalである。
linear receipt/tokenを使う場合はnon-duplicating / single-consumption / root-boundでなければならない。
既存のnonescaping `block(...)` helperは、claimをlinear valueとしてthreadし各control-flow pathでconsume/returnするなら、
このprotocolのergonomic sugarとして使用してよい。
そのためだけにexactly-once callable categoryを追加しない。

dependent / privileged named hookはcontainer-specific operation implementationの選択に使用してよいが、
hidden responsibilityのownerを置き換えるauthority mechanismではない。

### no general metadata-derived authority reconstruction

v0 coreはconceptualな:

```text
metadata says vacant -> mint slot<T>
metadata says fully raw/vacant -> mint whole Storage
```

という一般authority reconstructionを定義しない。

特にmetadata / pointerだけを根拠とする一般的なwhole-storage recovery primitiveはFixしない。

explicit raw partitionsがcallerに存在する場合はsafe `erase_slot` / `merge`でfull-range `Storage`を再構成する。
dynamic regionがresponsibilityを封じている場合は、少なくとも:

- all hidden live responsibilities have been ended / transferred
- all hidden responsibilities are vacant/raw-compatible
- no scoped claim is outstanding
- no conflicting stable borrow is live
- no transition is active

ことを満たした上でregion/root ownerをconsumeし、**保持していたorigin responsibilityを返す**。
これはmetadataから新authorityを再構成するoperationではない。

## 15.2 steady-state metadata / transition-local responsibility

`metadata is the occupancy SSOT` は、外部から観測可能なsteady stateについての原則である。
すべての内部instruction boundaryでmetadataだけが全責任を表すことを要求しない。

push / insert / remove / grow等の途中では、一時的に:

```text
public metadata state
physical/object state
```

が一致しないことがあり得る。

その区間では、未公開または取り外し中のresponsibilityを
scoped claim / transition guard / equivalent library-private stateが保持しなければならない。
これはsteady-state occupancy metadataの不要な二重管理ではなく、
現在transition中のresponsibility ownerを明示するものである。

inconsistent public invariantの間は:

- safe observerへcontainerを公開しない
- reentrant callbackからcontainer stateを観測させない
- overlapping claimを別経路から公開しない

ことを要求する。

fallible operationをtransition中に含める場合は、failure pathがcontrolを外へ返す前に:

- input responsibilityをcallerへ返す
- old region stateをrestoreする
- またはnew valid steady stateへcommitする

のいずれかをexactly once行わなければならない。
その保証を与えられないfallible external operation / callbackはtransition開始前に完了させる。

## 15.3 source/API surface status

Draft 17.3でFixするのはauthority semanticsであり、具体surfaceではない。

Provisional:

- linear receipt/tokenのexact type / spelling
- prefix/two-range helper API
- region consume -> whole `Storage` のsurface spelling
- compiler-private vs library-visible authority carrier

safe Vec-like prefix helper、ring two-range helper等をlibrary layerに置き、
一般claim protocolのproof burdenをcommon operationへ吸収してよい。

v0 coreはdynamic containerのために:

- arbitrary initialized-index set solver
- dependent occupancy type
- persistent raw-range capability
- general metadata-derived authority reconstruction

を追加しない。

---

# 16. aggregate / partial initialization / whole-value destructuring

## 16.1 ordinary aggregate value

ordinary binding 上の live aggregate について、
v0 は non-Copy field の **ordinary partial move** を提供しない。

例えば `pair: Pair<A,B>` から non-Copy field `a` だけを consuming extraction し、

```text
pair = partially moved
```

という binding state を作ることはしない。

non-Copy constituent を取り出す場合は aggregate 全体を value-use して destructure する。

v0 の最小canonical source formとして、semantic contextで既知のfixed-shape nominal aggregateに対し:

```text
aggregate_binding := 'let' TypeName '{' field_name (',' field_name)* [','] '}' '=' expression
```

をwhole-value destructuring bindingとして固定する。

例:

```text
let Pair { a, b } = pair;
```

このclosed formでは:

- aggregateは少なくとも1 fieldを持つ。
- patternはそのaggregateの全fieldをexactly once指定する。
- duplicate / missing / unknown fieldはcompile error。
- pattern中の各 `field_name` は同名のfresh local bindingも導入するshorthandとする。
- そのfresh local binding nameには§4.9および§21.8のordinary-name admissibility ruleを適用する。
  従って `let Type { unit } = expression` に加え、
  `let Type { match } = expression` 等もfield label自体ではなく、同名のreserved ordinary local bindingを導入しようとする点で不受理。
- field label `unit` / `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` 自体を一般に禁止するruleは本revisionでは追加しない。
- renaming / rest / nested patternはこのformに含めない。
- RHSは一度だけ評価し、whole aggregate valueを得た後にdestructureする。
- RHSがordinary bindingのnon-Copy aggregateならそのbinding全体をconsumeする。
- RHSがCopy aggregateなら通常のvalue-useに従ってaggregate valueをcopyし、source bindingはAvailableのまま。
- fresh field bindingsはwhole destructuringが成功した後に一括してscopeへ導入される。途中のpartially-bound stateはobservableにしない。

これはtuple patternではなくnominal aggregateのfield-name based whole-value destructuringである。

Draft17.45のCURRENT_SPEC選択時に限り、§21.4aの明示的なapplied nominal typeを用いる限定whole-value bindingも許可する。上記一般whole-value規則は維持し、任意のtype applicationや他のpatternを本節だけでadmitしない。

Draft17.46のCURRENT_SPEC選択時には、同じwhole-value binding規則を§21.4bが追加する具象型にも適用する。新しいpattern grammarや一般source拡張は行わない。

In the ordinary product category of §16.4, the same whole-value rule also allows an eligible plain or explicitly applied nominal pattern over its exactly typed RHS. The earlier closed envelopes still apply to their separate profiles.

`pair` が non-Copy ならこの destructuring は `pair` 全体を consume し、
fresh bindings `a`, `b` を生成する。

aggregate field が Copy の場合は、aggregateをconsumeせずfield valueだけをcopyしてよい。

例:

```text
let fd_copy = file@fd
```

`fd` が Copy なら `file` は Available のままである。

Draft 17.20のIssue #128では`local_name.field_name`がactual sourceとして固定されていた。
Draft 17.22は§17.1のlive source formを`local_name@field_name`へ改める。
なお上記`file@fd`はgeneric fixed aggregateの**概念的なCopy field read例**であり、
これだけで任意の`File`/`fd`をactual-sourceへadmitしない。
Draft17.20/17.23時点はregistered AVS `Pair { left: u8, right: u8 }`のdirect localへ限定していたが、
本Draft17.33では§17.1の**completeな非再帰二-u8 nominal**を同じone-level direct lexical field sourceのeligible setへ加える。
それ以外のgeneric aggregate、general member-expression、unknown-field lookup、nested/ref/ptr-base projectionを許可するものではない。

一部の field を変更した新しい aggregate が必要なら、
whole-value destructuring 後に再構成できる。

```text
let Pair { a, b } = pair

let next =
    Pair {
        a: transform(a),
        b: b
    }
```

functional-update sugar は将来追加できるが、v0 core semantics には不要。

### nominal non-Discardable と destructuring

`nondiscardable` restriction は hidden destructor / hidden obligation token を生成しない。

したがって:
```text
nondiscardable struct FileOwner {
    fd: i32
}
```

を whole-value destructure した場合:

```text
let FileOwner { fd } = file
```

`file` 自体は明示的に consume されたものとする。

以後の obligation は生成された field bindings の型に従う。
`fd: i32` が Discardable なら、compiler は `close(fd)` が呼ばれたことまでは証明しない。

representation を外部 code から直接 dismantle させたくない場合、
future module / visibility mechanismで field access / destructuring を制限する。

Draft 17.22の§28.6は将来のdefining-module-private representationを
no-foreclosure design directionとして明示するが、
現在のone visibility domainへ新しいprivate access enforcementを導入しない。

Draft 12 v0 はone visibility domainなので、
representation hidingに依存するabstraction enforcementまでは提供しない。

これはv0 prototypeの既知の制限であり、
将来visibilityを追加してもwhole-value destructuring semantics自体は変更しない。

## 16.2 aggregate construction / safe in-place partial construction

ordinary safe v0 coreでは、**まだliveでないaggregate rootのfieldだけを個別にlifetime-startする
safe field-by-field in-place construction protocolを持たない**。

ordinary aggregateはまずsemantic valueとして構築する。

v0 の最小canonical source formとして、semantic contextで既知のfixed-shape nominal aggregateに対し:

```text
aggregate_expr := TypeName '{' field_init (',' field_init)* [','] '}'
field_init     := field_name ':' expression
```

をaggregate value construction expressionとして固定する。

- aggregateは少なくとも1 fieldを持つ。
- declared fieldをexactly once指定する。
- duplicate / missing / unknown fieldはcompile error。
- field initializerはsource orderでleft-to-rightに評価する。
- field source orderとsemantic field identityは別であり、field名で対応付ける。
- 各initializerのCopy / consume / dependency semanticsは通常のexpression ruleに従う。
- constructionはcomplete semantic aggregate valueを一度に成立させ、target storage上のpartially-live aggregateを公開しない。
- aggregate declaration syntax、field shorthand construction、functional updateはこのclosed formに含めない。

Draft17.45のCURRENT_SPEC選択時に限り、§21.4aで選択するexplicit applied nominal constructionにも同じwhole-value規則を適用する。他の型適用、構築や宣言sourceの一般化はこの例外に含めない。

In the ordinary product category of §16.4, apply these complete named construction rules to eligible plain or explicitly applied nominal products in their specified expression positions.

例:

```text
let value = Pair {
    a: make_a(),
    b: make_b(),
};

initialize(pair_slot, value, stable_domain)
```

aggregate value construction中のtemporary value flowはordinary expression / binding semanticsであり、
target `slot<Pair>` 内にpartially-live `Pair` objectを公開することを意味しない。

`initialize(slot<Pair>, value, ...)` がwhole `Pair` root lifetimeを開始し、
その時点でfixed field/subobject incarnationsもordinary structural semanticsに従って開始する。

compiler/backendはobservable semanticsを変えず、途中のpartially-live target stateを
safe programへ露出しない限り、physical in-place constructionへ最適化してよい。

safe field-by-field in-place aggregate constructionがreal workloadで必要と確認された場合、
construction subobject / commit等の意味論を別途設計する。v0では **Deferred** とする。

final-address-dependent / self-referential constructionが必要な場合も、
それだけを理由にsafe future-incarnation `ptr<T>`やpartially-live fixed fieldを導入しない。
v0ではwhole-root lifetime-start後のexplicit fixup、logical handle / registry、
またはlocalized `unchecked` / foreign raw-location construction boundaryを用いる。
将来safe construction mechanismを追加する場合も、fixed fieldをindependent lifetime rootとして扱う必要があるとは限らず、
construction-only stateとして独立設計する。

dynamic-index partial initialization / custom container occupancyは§15どおり
container metadata + localized `unchecked` bridgeで扱う。

## 16.3 bounded recursive nominal header / exact completion

Draft 17.21はIssue #142のfirst lexical-root topology gateに限り、
one semantic compilation unit内で **at most one** bounded recursive aggregate declarationをadmitする。

closed source shape:

```text
bounded_recursive_aggregate_decl :=
    'struct' nominal_name '{'
        link_field ':' bounded_recursive_link_type ','
        payload_field ':' 'u8' [',']
    '}'

bounded_recursive_link_type :=
    'Option' '<' 'ptr' '<' target_nominal_name '>' '>'
```

semantic restrictions:

- `nominal_name` はordinary top-level nominal declaration nameとしてadmissibleでなければならない。
- `link_field` と `payload_field` はdistinct fixed-field labels。
- `target_nominal_name` はこのbounded profileでは **same declaration identity** `nominal_name` へ解決しなければならない。
  unknown target nameはunknown-type error、別nominal targetはprofile外である。
- field count / order / typesは上記exact shapeだけ。
- nominal restriction、additional field、nested/general member declaration、array、ref、slot、
  arbitrary generic field typeは本profileに含めない。

代表形:

```text
struct Node {
    next: Option<ptr<Node>>,
    payload: u8,
}
```

`Node` / `next` / `payload` 自体をspecial builtin nameにはしない。
上記はshapeの代表例であり、semantic identityは§28.3どおりsource spellingそのものではない。

### 16.3.1 header creation

bounded declarationのname-admissibility / duplicate top-level collisionを検査した後、
field type resolutionより前にそのdeclarationへstable nominal header identity `H` を割り当ててよい。

`H` は:

- same semantic compilation unit内でstable
- later exact completion後も同じnominal declaration identity
- source path / textual order / byte offset / backend C type nameとは独立

である。

header creationはaggregate value constructionではない。
incomplete stateはcompiler semantic stateであり、
programmer-visible `forward struct` / `incomplete` qualifierやC compatible incomplete typeを導入しない。

### 16.3.2 incomplete headerで許可すること

first gateでincomplete `H` がparticipateできるtype formationはexactly:

```text
ptr<H>
```

のdirect target identityだけとする。

`ptr<H>` は§4.4どおりCopy + Discardableであり、
target `H` のfield set / structural properties / physical layoutを要求しない。

このpermissionはrecursive declaration resolution用であって、
completion前の `H` について以下を許可しない:

- `H { ... }` aggregate value construction
- whole destructuring
- fixed-field projection / field lookup
- `Copy(H)` / `Discardable(H)` 等full-shape property query
- ordinary value/local/root creation of type `H`
- `ref<...,H>` / `slot<H>` 等をrecursion-breaking constructorとして扱うこと
- source-visible lifetime / layout / ABI query

このprofileで `ptr<H>` typeを形成してもptr valueは生成されない。
従って§10.3のsafe pre-lifetime ptr minting禁止を弱めない。

### 16.3.3 exact Option link instantiation

`bounded_recursive_link_type` の `Option<ptr<H>>` は、
§26のpredefined generic `Option<T>` を `T = ptr<H>` で具体化した
ordinary closed nominal sumである。

このexact instantiationについて:

```text
None
Some(ptr<H>)
```

だけを持ち、Copy / Discardable、constructor、match、conditional payload occurrence、
whole-sum replace/reset等は§26をそのまま適用する。

same semantic unitで同じ `Option<ptr<H>>` type source formが再出現した場合、
同じpredefined Option declaration + same type argument identityからなるsame concrete typeへresolveする。

本profileは:

- arbitrary `Foo<T>`
- general generic type parser
- generic inference
- user-defined generic sum declaration
- specialization

を追加しない。

completion後、exact `Option<ptr<H>>` type formは§26.3の `sum_type` として使用してよい。
従ってconstructor spellingは既存ruleの:

```text
Option<ptr<Node>>::None
Option<ptr<Node>>::Some(p)
```

であり、新しいnullable-ptr constructorを導入しない。

### 16.3.4 value-containment cycle validation

bounded declaration graphでは、aggregate fixed fieldとsum payloadを
**value-containment edge** とする。

first gateでselected recursion-breaking constructorは `ptr<T>` だけである。
`ptr<T>` からtarget `T` へのtype relationはtyped target relationではあるが、
value-containment edgeではない。

従ってsemantic cycle validationではconceptually:

```text
aggregate field edge      : follows
sum payload edge          : follows
ptr target edge           : stops value-containment traversal
```

とする。

bounded nominal header `H` からvalue-containment edgeだけを辿って `H` 自身へ戻るcycleが存在すればrejectする。

例:

```text
Node { next: ptr<Node> }                 // ptr barrier -> admissible criterion
Node { next: Option<ptr<Node>> }         // aggregate -> sum -> ptr barrier -> admissible
Node { next: Node }                      // unbroken by-value cycle -> reject
```

mutual declaration sourceは本profileではadmitしないが、criterionは将来:

```text
A { b: B }
B { a: A }                               // unbroken by-value cycle -> reject

A { b: ptr<B> }
B { a: ptr<A> }                          // ptr barriers -> candidate admissible
```

と拡張できる形を保持する。

この判定はsemantic type/value containmentに基づき、
C struct size / target ABI / physical offset / backend recursive-type acceptanceをoracleにしてはならない。

### 16.3.5 exact completion

field type resolution、selected Option instantiation、value-containment cycle validationが成功した後、
header `H` をexactly once completionする。

completionで:

- complete fixed field set / declaration-order field identityをcommit
- each field type identityをcommit
- opaque projection metadataを作成可能にする
- §4.5によりCopy / Discardableをderive
- aggregate construction/destructuringとfull-shape typecheckingをadmit可能にする

このbounded Node shapeでは:

```text
Copy(ptr<H>)                    = true
Discardable(ptr<H>)             = true
Copy(Option<ptr<H>>)            = true
Discardable(Option<ptr<H>>)     = true
Copy(H)                         = true
Discardable(H)                  = true
```

である。ただし将来nominal restrictionを追加する場合の§4.6は別途通常どおり適用する。

completionはidempotent APIではない。
same field setを二度completeする場合もduplicate completion errorであり、
different field set/typeを二度目に与える場合はinconsistent completion errorである。

semantic-unit declaration registration終了時にincomplete headerが残ればerror。
unknown field type / unresolved target / cycle error / duplicate/inconsistent completionを含む失敗では、
headerだけがpublic canonical contextへ残るpartial registrationを許さない。
semantic-unit registration transaction全体をrollbackする。

### 16.3.6 whole-unit collection / source order

本bounded declaration categoryについてfrontendはconceptually:

```text
collect bounded recursive aggregate declaration
    -> admit/check top-level name
    -> create nominal header H
    -> resolve Option<ptr<H>>
    -> validate value-containment cycle
    -> exact completion
    -> check value/function bodies
```

と処理する。

same semantic compilation unitではphysical file / textual declaration position / function positionにより
header visibilityまたはcompletion resultを変えてはならない。
value/function body checkingはrequired bounded type declarationsのcompletion後に行う。

これは§18.1 function signature collectionと同じくclosed declaration-category-specific ruleであり、
all future declaration categoriesへgeneral forward-reference semanticsを付与しない。

source-visible prototype / forward `struct Node;` / C-style incomplete declarationは追加しない。

### 16.3.7 existing runtime semanticsとのcomposition

completion後のNode objectはordinary fixed-shape nominal aggregateである。

- fixed fieldsは§3.8 / §14 / §17のexisting fixed-subobject identityに従う。
- `next: Option<ptr<Node>>` fieldはfixed field placeであり、そのcurrent Option payloadだけが
  §26のconditional occurrenceを持つ。
- persistent ptr payloadはtarget Node provenance/incarnation relationを保持するが、
  ptr value自体はtarget EndRootをblockしない。
- target EndRoot後のstored ptrはdangling tokenとなり、safe reacquisitionは§10.1でrejectされる。
- same physical locationにfresh Node incarnationが開始してもold ptrは復活しない。
- future field replaceで `next` valueがchangeする場合、fixed field/root incarnationはexisting field ruleどおりpreserveされ、
  old Option payload occurrenceは§26.7 / existing Reset ruleどおりendし、新payload occurrenceが必要ならfreshに開始する。
- sibling `payload: u8` current-value fact/incarnationはknown-disjoint sibling ruleどおりpreserveできる。

Draft 17.21ではこの§16.3はNode declaration/type graphだけをadmitし、
Draft 17.22時点のactual-source `@` field profileはPair/u8限定だった。
Draft 17.23では§17.1のclosed source profileをtargetedに拡張し、
**exactly completed bounded recursive nominalのcommitted link fieldだけ**を
`node@next` readおよび`loan_write(node@next)`のeligible fieldとする。
payload field / nested / ptr-base / ref-base / general Node member sourceは追加しない。
旧`node.next` spellingはDraft 17.23のlive field sourceとして不適格である。


### 16.3.8 Draft 17.34 — exactly one completed H + exactly one two-u8 T の同一unit source合成（**CURRENT_SPEC選択時にADOPTED / BOUNDED**）

**本節だけのpositive unit profile**（既存§16.3／§17.1の各個source法則を維持）:

```text
bounded_mixed_H_T_unit :=
    exactly one completed one-link bounded_recursive_aggregate_decl H
    + exactly one separate bounded_two_u8_nominal_decl(T)
    + one finite set of ordinary non-generic fn declarations and an ordinary
      fn main()->unit, each separately eligible under the already selected
      H two-allocation / known-owner and T direct-field known-call profiles
```

- Hは§16.3の**exactly one** completed self-recursive `struct H { link:Option<ptr<H>>, payload:u8 }`（labelは宣言された正しい名称と順序）とする。Hのself-targetは**そのH自身のnominal identity**だけを参照する。§3.2／Draft17.26の**ちょうど二つの静的`try_allocate_one<H>()` site**は同じH nominalを二度allocationするのであり、二つのrecursive nominal declarationsではない。§18.1a–bの既選定named receiver／producer、live-tail nonCopy local→`return`→callerでのmatching R/Allocation/Domainの所有・明示的terminal cleanupは従来のclose profileとすべてのfailure world・nonCopy availability条件の範囲内に限る。§18.1cの別個のcustody routeを本合成が一律に拡張するものではない。§3.2b五root／三link H専用main sourceのfunction-count／三field規則は**従来どおり**であり、この一link mixed unitから自動的にadmitしない。
- Tは§17.1 Draft17.33の**exactly一つ**のcomplete nonrecursive ordinary nominal `struct T { field0:u8, field1:u8 }`（unique declared labels、derived Copy+Discardable）とする。Tのlexical originalが二つあってもT nominal declarationは**一つ**。T originalの`local@declared_field`は正確な**(nominal T, declared index 0/1)**、元PlaceId/incarnationとchild ValueFactを使う。`loan_write(...){|w|...}`は既存のordinary nonexclusive scoped/nonescaping `ref<write,u8>`であり、`replace`は**実際に更新前のchildのCopy値**を返す。異なるlexical T rootへそのCopy値を使ってwriteしてもroot間でoriginal/child authorityを複製しない。片方のHからTの権限を、またTからHのAllocation/Domainを生成しない。
- この**一つのphysical source input／一つのsemantic compilation unit**内で、**H→TまたはT→Hのどちらのtop-level宣言順序**もsource eligible。§18.1に既に選定されたordinary non-generic `fn`が両structの**前・間・後**に位置する場合も、この**閉じた混合unit source**に限り明示的に認める。**関数の途中配置自体はこの候補で新たに選定するsource grammarの一部**であり、旧AVS-first/fn-order parserの挙動や§18.1を万能な`compilation_unit := item*`へ読み替えたものではない。二つの型は関数signature/definition bodyの検査前に同一transaction上でname collision／header completion／field resolutionが完了していなければならない。§18.1の関数**name/signatureはbodyの前に宣言順序に依存せず見える**が、それだけで任意のH/T helper source、indirect/recursive call、任意のowner result、未知scopeへのeffectが選定されるわけではない。各関数のparameter/result、call count／location／actual body／known direct callとcallerの事前関係は**対応する旧bounded source subsectionに個別に従う**。
- 同じordinary top-level namespaceでH、T、ordinary `fn`の名前衝突・重複はsemantic error。Hのincomplete headerは正しいHの`ptr<H>` target以外へ拡大しない。TにHのlink field/recursive propertyを代入しない。source initializer nameとfield declaration indexは§16.2に従い、C struct layoutやnumeric TypeId/ValueIdの一致は型の同一性ではない。登録はtransactionalで、bad second declaration／OOM／H completion failure／duplicate helper／definition-time rejectionが発生すればpartial H/T/function・issued rootがcanonical semantic contextへ漏れない。
- 合成sourceで呼ばれる**すべてのnamed helper**は元の関数定義と各call-siteで独立にcheckedされる。Hのactual producer/terminal consumerは同じH heap-original/backing/Allocation/Domain関係をsource-issuedで証明し、Tのactual write helperはそのcallが参照した**正しい元lexical original**とcurrent old-Copy/updated child/sibling/loan closureをsource-issuedで証明する。ValueFact／PlaceId／incarnationはissuerとworldで修飾して検査し、等しい数値だからという理由で別nominal、別original、別call frameの権限を合流・輸入しない。callerで旧Copyが実使用されたか、heap releaseが実際に全failure pathを通るかは**sourceの真正な効果**で検査する。未呼出helperがあるだけではM7 workload正例にならない。
- 従前の静的違法例は引き続きreject: 同名H/T/関数、H self-linkがTまたは別nominalをtarget、wrong T field type／label／index、same-layout foreign Tのstructural cast、ended rootのref、read→write格上げ／loan escape、nonCopy `LiveTail`の二重consume・drop、wrong heap R/A/D、0/1 allocation失敗時のcleanup欠落。**今回新sourceの対象外**なのは二つのrecursive H declarations、二つの別T nominal declarations、generic multi-nominal source、separate compilationや三link Hへの追加helperであり、それらを現coreが本質的にunsafeだからと断定しない。legal bodyだが現実装がproof/target C17を支えない場合は`implementation unsupported`としてfail closed／生成Cはzero、owned authenticityを緩めない。

**source-positive order sketches（これらは宣言・named operationの抜粋であって、heapの全failure-pathを省略した単独実行可能な完全sourceではない）:** 完全な実利用source bytesと全cleanup/owner呼出しは、P #746の事前凍結した[calibration_batch.nl](https://github.com/wakairo/NewLang_Compiler/blob/0bd666fc20032504eb9232502b702f1e6f777b52/evidence/p746/sources/calibration_batch.nl)（SHA256 `7197abc253ceac6839ab51c4ed72e5ee1f56c95f5e36a6991214fd95bbad84ce`）と[archive_window.nl](https://github.com/wakairo/NewLang_Compiler/blob/0bd666fc20032504eb9232502b702f1e6f777b52/evidence/p746/sources/archive_window.nl)（SHA256 `9fbdc2594e54ba2587fb951e7ed38af2e058311f00b70f321a5499d40d399bc7`）にあり、**両方とも現固定parserでCLI3停止**、native PASSではない。前者はlexical first26→63、old26を別rootの202→26へ書き、H payload37/151、二heap-originalの0/1/2 cleanupを予測。後者はheap先行、T high193→71とold193を別T low88→193、H payload59/211を予測。

```newlang
// H-first, T-second; name examples and actual named effects from P #746.
struct BatchCell { next: Option<ptr<BatchCell>>, sample: u8 }
struct Calibration { offset: u8, limit: u8 }
fn tune(slot: ref<write,u8>, requested:u8)->u8 {
    let previous=replace(slot,requested);
    return previous;
}
fn release_batch(edge:ref<write,Option<ptr<BatchCell>>>,
                 address:ptr<BatchCell>, allocation:Allocation,
                 domain:LifetimeDomain)->LiveTail {
    let removed=replace(edge,Option<ptr<BatchCell>>::None);
    let owner=LiveTail{owned_ptr:address,owned_domain:domain,
                       owned_allocation:allocation};
    return owner;
}
// In real main: let sensor=Calibration{offset:u8(26),limit:u8(118)};
// let log=Calibration{offset:u8(4),limit:u8(202)};
// let old=loan_write(sensor@offset){|w|tune(w,u8(63))};
// let old_destination=loan_write(log@limit){|w|replace(w,old)};
// Then §3.2 two same-H allocation/match, link, release_batch,
// caller-owned return handling and exact 0/1/2 terminal cleanup.
```

```newlang
// T-first, H-second; deliberate top-level fn interposition newly selected
// only within this exact mixed-unit source category.
struct Thresholds { low: u8, high: u8 }
fn tune(slot: ref<write,u8>, requested:u8)->u8 {
    let previous=replace(slot,requested);
    return previous;
}
struct QueueItem { queued: Option<ptr<QueueItem>>, tag: u8 }
fn release_batch(edge:ref<write,Option<ptr<QueueItem>>>,
                 address:ptr<QueueItem>, allocation:Allocation,
                 domain:LifetimeDomain)->LiveTail {
    let removed=replace(edge,Option<ptr<QueueItem>>::None);
    let owner=LiveTail{owned_ptr:address,owned_domain:domain,
                       owned_allocation:allocation};
    return owner;
}
// In real main: after two same-QueueItem fallible heap allocations
// and link, let active=Thresholds{high:u8(193),low:u8(12)};
// let backup=Thresholds{low:u8(88),high:u8(207)};
// let old=loan_write(active@high){|w|tune(w,u8(71))};
// let displaced=loan_write(backup@low){|w|replace(w,old)};
// Then release_batch(...) local LiveTail return and terminal cleanup.
// The unchanged full archive_window.nl uses adjacent H/T declarations;
// this interposed arrangement is a candidate source sketch, NOT tested.
```

**§4.2 disposition and implementation gating:** [Coordination Gate E](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354167119)で旧Draft・DIと差分を独立審査済み。**KEEP** DI-001 `@`/`::`, DI-006/007 scope/projection, DI-009–014 bounded R/A/D/owner/nonCopy/failure worlds, DI-017 name-independent two-u8 T and both-field Copy semantics. **INTENTIONALLY EXTEND (source-only)** one physical unit's H+T coexistence, declaration order and bounded `fn` interposition under old signatures/bodies. **REPLACE** no existing value/ownership/ABI rule. **DEFER** general multiple-nominal/recursive recursion, different semantic units, generalized API/ABI/FFI/modules, visibility/private library invariants, Array/Some/element, traits/effects, broader H shape/call effects. Gate EはDraft17.20 Pair、17.21 H、17.23 link、17.26同一Hの二site、17.27–29 H owner source、17.33 T source、DI-001/006/007/009–014/017、P #746初回拒否、M #747裁定を照合済み。 A future P Stage1 tests parser/nominal registration/transaction and Stage2 tests independently authentic dual-carrier checked C17/native and all safety negatives; neither is authorized by this draft. Stop before accepting forged issuer facts/new authority or relaxing an older exact function profile.


## 16.4 Draft17.47 — ordinary by-value Copy nominal products

**Status and precedence.** This subsection takes effect after independent review and protected-main selection of Draft17.47. It provides the ordinary product source category defined below. Where this category applies, it replaces the ordinary-only one-leading-declaration/two-`u8` limits of §17.1 and the use-context limits of §§21.4a–b for the specified positions. The earlier forms remain valid under their applicable rules. The old exact H compositions, Array/sum and other separate source profiles retain their own admission and effect rules. In particular §16.3.8's exact H+T exception and the two-`u8` T used in its later siblings do not acquire the admission rules of this subsection. A failed ordinary eligibility check cannot reinterpret a source as an alternative privileged operation.

### Product declarations, completion and eligible members

```text
ordinary_product_decl :=
    'struct' nominal_name '{' member_decl (',' member_decl)* [','] '}'

member_decl := field_name ':' member_type
```

A product declaration has one or more distinctly named fixed fields. Field labels use the existing field-name convention, which permits ordinary-reserved spellings as labels where the base field grammar does. A whole-pattern shorthand would introduce an ordinary local with that spelling and must pass §16.1's distinct binding-name check. An ordinary product source unit can contain any finite number of such declarations and ordinary non-generic functions, including functions before, between or after the plain product declarations. The unit may also contain the existing single family declaration of §§21.4a–b with its existing schema and type-argument source eligibility. If the unit contains ordinary `main`, its optional family declaration precedes the body of `main` in the same physical input. A unit without `main` may be admitted and checked under this category when it otherwise satisfies its rules. This category uses §28's one semantic compilation unit, ordinary lexical namespace and declaration identities. Executable entry validation and the original closed §§21.4a–b profile retain their existing entry-point requirements.

Collect the relevant names and check collisions in the shared unit before resolving product fields and function signatures. Ordinary product definitions and used concrete family instances must be semantically complete before checking signatures and independently checking function bodies. A member name may resolve to a later product declaration of the same unit. Resolve field types in the declaration's type context, without consulting actual values. The by-value product dependency graph must be finite and acyclic. An unresolved type, illegal or duplicate ordinary declaration, duplicate field label, invalid type application, cyclic by-value containment, or inconsistent or incomplete definition is an error even without a value use. Commit each coherent field set and its types exactly once. If checks or resources fail during registration, the unit publishes neither an incomplete definition nor partial type, function or issued-value state. This category defines no source-visible forward declaration.

An eligible member type is either an ordinary, already source-admitted storable value scalar of the signed, unsigned, modular, `usize`, `bool`, `byte`, `char` or `unit` categories, or an eligible completed product. The scalar's own exact type and target constraints apply. A product within this category may be plain or an explicit concrete instance of the existing family schema. Check the family definition even if no instance is used. For each concrete instance resolve every actual type argument under §§21.4a–b, substitute the actual type into the registered field types, and validate the concrete members and layout by the same rule. An instance is identified by the declaration and ordered resolved arguments. Equal scalar widths, layouts, labels or representations never identify distinct nominal declarations or distinct resolved arguments.

The resulting complete product and all its constituents must be Sized and Copy under §§4.2, 4.5–8, 21.1–4 and 23. Copy implies Discardable. An already applicable stronger nominal property restriction continues to apply. This rule introduces no property declaration syntax, positive Copy override, new family schema or argument category, inference, constraint, or assumption that an unconstrained Sized formal is Copy. Field count, label spelling, member width, function placement and example shape are not additional eligibility predicates. A field's semantic identity is the exact nominal type plus its declaration index, established during completion. The declaration-indexed member types are the inputs to checked layout, with the implementation's private order and mapping governed by §23.

### Ordinary source positions and value operations

An eligible plain type or an explicit eligible application `F<A>` can occur as a member type in a plain product, as the type of a named aggregate construction or whole-value pattern, or as an exact by-value parameter or result of an ordinary non-generic function. The existing generic-family definition and type-argument rules still govern `F<A>`.

Within this source unit an eligible constructor or whole pattern is available in each otherwise eligible ordinary expression or binding context. The old §21.4a–b restrictions to the main lexical scope, one/two original constructions, one whole pattern with a simple local RHS, and profile-specific initializer forms do not constrain these eligible ordinary contexts. An initializer still has to be an independently admitted expression with exactly the resolved field type, including any producer's own lexical and operation rules. This clause does not authorize new numeric/byte conversions or inference, ordinary local type annotations not otherwise admitted, associated registration or generic calls.

- Use the complete named constructor under §16.2, with each declared label exactly once. Evaluate initializers once each in written left-to-right order. Associate their values with the resolved fields by label. The result is a complete semantic value.
- Use the exact whole pattern under §16.1, with each declared label exactly once and an exactly matching nominal RHS. Evaluate the RHS once and apply ordinary Copy. Each shorthand creates a fresh ordinary binding under the existing name rules. Install all bindings together.
- In an otherwise legal current, available, in-scope lexical binding or by-value formal `local`, including an applied product local or formal, `local@field` reads a Copy of that exact declared child's actual current package. Under the existing lexical-loan rules, `loan_write(local@field){|w| … }` provides scoped ordinary nonexclusive write access to that child. The operation uses the original placement and actual fixed child projection, incarnation, currentness, permissions and dependencies under §§11–14 and 17. A legal `replace` returns the actual displaced package, updates affected child and ancestor current facts, and preserves the fixed incarnations and unaffected sibling facts under §17.4. A nested member value can first be copied or extracted by a whole pattern into a lexical binding for a later direct projection. This clause adds neither a chained projection nor an arbitrary-expression, ref-base or ptr-base projection.
- Copy preserves the source's availability and applicable dependencies. A copied value in a new placement has its own root and dependent fixed child incarnations. Neither a nominal identity, a typed value nor a layout fact supplies the source placement's authority to the new placement.

### Ordinary by-value calls and results

Apply §§13.5c, 18 and 19 to an otherwise eligible ordinary known direct call. Any number of exact product formals may occur at any position among otherwise eligible by-value formals. An eligible product may be its exact result type independently of the formals. Other signature positions remain governed by their already selected rules. This clause does not select a new composition with an authority-bearing route. Evaluate actual expressions once each in written left-to-right order. Match the actual's nominal type to its formal position and bind the actual Copy as a fresh callee local with its own fixed child identities. Match each normal tail value or explicit `return expr;` to the exact result type using ordinary value-use. The caller's original remains Available. Distinct invocations and repeated uses of the same value have their own genuine activation and placement.

Check every definition independently using typed symbolic formals with unknown packages where required, including unused functions. At each call relate the actual packages and dependencies to the corresponding formals, the checked body effects, and its actual result and post-state. A change to a copied formal's child affects that copy and its dependent facts. The caller's original and other unaffected state keep their actual packages. Existing checks for all exit paths, closed scopes, applicable dependencies and unresolved state still apply. A call, a local write loan and a return cannot launder scope or dependency. This reuse of ordinary calling rules adds no control-flow construct, alias rule or recursion policy.

### Target, evidence and boundary

Require a complete, coherent storable layout for the actual target. Derive size, alignment, range and non-overlap obligations from the resolved, declaration-indexed constituents and the chosen aggregate placement. §23 allows a private representation with a verified mapping, including a physical field order different from the declared field order. Padding is outside the semantic value. A direct C17 implementation must bind its assumptions to the emitted configuration, check the actual scalar carrier facts including the range, size and alignment of `size_t` when it represents `usize`, and verify the aggregate size/alignment and field correspondence. A value range or an unrelated host fact is insufficient to establish target alignment. Missing or inconsistent facts prevent checked output. These are target-private checks and confer no source-visible offsets, representation query, fixed memory order, stable ABI or FFI contract.

A downstream checked artifact must authenticate the unit/type/field, source value, original place/incarnation and child, ordered initializer and call actual, formal, result, scope and relevant effect in the correct issuer and world. Use the existing source-issued relations and preserve their failure and rollback rules. Layout equality, numerical identifier reuse, equal values and an emitted C declaration do not establish these relations. Reject an actual violation, and refuse checked output when required proof or target facts cannot be established. A compiler may report an unsupported source-implementation or backend path separately from a source-law rejection.

This ordinary category does not admit any new Array/sum, recursive H, ptr/ref/span, address-token, or affine-authority member or source composition. Existing lifetimes, loans, nonescape rules and issuer requirements carry forward. Generic functions, new generic type applications beyond the existing family and arguments, partial moves, field-by-field initialization, separate compilation, new representation or ownership authority and unrelated source profiles are outside this change.

### Representative source and refusals

The following is a prediction under §16.4 for a target that can represent the literals. The field counts, labels, widths, positions and literal values illustrate the rule.

```newlang
struct Counter { amount: usize }
struct Mark<A> { flag: u8, item: A }

fn keep(report: Report) -> Report {
    report
}

fn relay(record: Report, choice: Mark<usize>, accept: bool) -> Envelope {
    let incoming = choice@item;
    let previous = loan_write(record@total) { |w| replace(w, incoming) };
    let old_choice = loan_write(choice@item) { |w| replace(w, previous) };
    let reused = choice@item;
    return Envelope {
        code: Counter { amount: reused },
        packet: choice,
        data: Report { valid: accept, total: record@total, tag: record@tag }
    };
}

struct Report { tag: u8, total: usize, valid: bool }
struct Envelope { data: Report, packet: Mark<usize>, code: Counter }

fn main() -> unit {
    let low = usize(1);
    let high = usize(2);
    let accept = low < high;
    let report = Report { valid: accept, total: usize(513), tag: u8(201) };
    let input = Mark<usize> { item: usize(759), flag: u8(19) };
    let result = relay(keep(report), input, accept);
    let Envelope { packet, code, data } = result;
    let Mark<usize> { item, flag } = packet;
    let caller_total = report@total;
    let caller_item = input@item;
    unit
}
```

The first field replacement returns 513 and the second returns 759. The result retains the updated `data.total` of 759, `packet.item` and `code.amount` of 513, and the exact untouched flags and tag. The caller's `report.total` and `input.item` stay 513 and 759. The exact whole binding copies the result, with fresh bindings. These expected values do not establish runtime execution.

Empty products, duplicate fields, missing/unknown/duplicate initializers or whole-pattern labels, unresolved member types and unused direct or indirect by-value cycles reject. A different same-layout nominal, or `Mark<byte>` where an exact `Mark<u8>` is required, rejects as a type mismatch. An unadmitted argument, an authority-bearing member, or a chained projection is outside this source category. Returning a loan or using a stale child, wrong field index, foreign original or expired scope cannot yield checked evidence. Resource or target-binding failure cannot leave a partially registered unit or a successful checked output. Compiler SOURCE, CHECK, owned validation, C17 and native execution for this candidate are **NOT_RUN** in this source decision. Independent verification of the exact Draft and implementation requires separate evidence.


---

# 17. typed location projection

## 17.1 live aggregate field

```text
ref<write, Pair> -> ref<write, A>
```

のような statically-known field projection は safe。

For an eligible ordinary lexical local or by-value formal, §16.4 selects the plain and concrete applied product cases of the existing direct `local@field` Copy and scoped write-loan spellings. The older closed routes below retain their own domain, including the exact H-bearing and Array compositions.

### Draft 17.25 exact H link ref-base source slice

§17.1冒頭に既に存在するtyped `ref<read/write,H>`から
statically-known fixed fieldへの**mode-preserving ref projection**に、
以下のclosed sourceを対応させる。
§17.23の`local_name@link` direct-live-local Copy read /
`loan_write(local_name@link)`とは**base categoryとresult typeが異なる**。

```text
bounded_ref_link
    := ref_name '@' field_name

bounded_ref_link_read
    := 'read' '(' bounded_ref_link ')'

bounded_ref_link_write_destination
    := bounded_ref_link   // operand to existing replace/store by ref<write,T>
```

- `ref_name`は現scopeでliveなordinary lexical **ref binding**であり、
  static typeはexactly `ref<read,H>`または`ref<write,H>`。
  baseのstatic ref-kind/target typeをfield spellingより前に確認し、
  §16.3 exactly completed `H`以外、ptr、aggregate valueや
  arbitrary expression baseはこのrouteでは扱わない。
- `field_name`は`H`に宣言・completedされた**committed**
  recursive `Option<ptr<H>>` link fieldのみ。別field、
  `payload:u8`、incomplete/unknown projectionはreject
  （同じ`@`categoryのまま、別candidateへfallbackなし）。
- `r: ref<read,H>` の `r@link` は
  exactly `ref<read,Option<ptr<H>>>`。
  `w: ref<write,H>` の `w@link` は
  exactly `ref<write,Option<ptr<H>>>`。
  **ref modeは常に維持し、readからwriteやexclusiveへの
  implicit conversionは禁止**。
  write refをread consumerへ渡す必要がある場合だけ§11.4
  explicit selected-contextのsafe weakeningが可能。
- projected refはfixed-childに対する既存の
  **opaque `ProjectionId`**を使用する。fieldのplace/incarnationは
  enclosing rootに従い、新たなindependent lifetime root/placement/backingを
  mintしない。root refのscope identityとそのD stability evidence、
  source root/provenance、current value/occurrence dependencyを
  追加・伝播させる。nested loanならscope shorter、outer escape不可。
- `read(r@link)`は既存§17.4で使うref readの
  **exactly `Option<ptr<H>>` Copy current-value operation**に
  限るselected builtin source spellingで、ptr provenance /
  hidden dependencyをそのままCopyする。生成されるfield refそのものを
  ptr-tokenへ変えたり、read後にwrite authorityを提供しない。
  `read(w@link)`も既存write->read weakening/read authorityで許可するが
  `r@link`を`replace`destinationにすることはできない。
- `replace(w@link, Option<ptr<H>>::Some(p))`や
  `replace(w@link, Option<ptr<H>>::None)`は、
  resolved `ref<write,Option<ptr<H>>>`を§17.4既存primitiveへ渡す
  **one bounded source expression operand**。
  `Change(L)`はlinkとancestor current factsを更新し、
  known-disjoint payload siblingとfixed root/link incarnationを保持する。
  §26 conditional `Some` payload occurrenceは`Reset`時に終了/再開始される。
  surviving Value(root/link)、Occurrence、scope dependenciesが
  invalidatedされるならreject; unknown effectをsafeと仮定しない。
- projected ordinary refsがliveでも、それだけではwriteは排他的にならない。
  noalias、automatic borrow/reborrow、implicit dereference、
  pointer ownership、field lifetime end権限を導入しない。
  source `p@link` with `p:ptr<H>`は依然未許可で、
  `r.link`、`r::link`、nested/other-field/general memberも未許可。
- `read` built-inはこのresult type/candidate fieldに**限定**する。
  general `read(ref<T>)`、arbitrary ref field syntax、generic/read API、
  copy-if-Copy over all typesのsource designは別途裁定を要する。

#### Minimal heap-head / lexical-tail witness (future P contract only)

```newlang
struct Node { next: Option<ptr<Node>>, payload: u8, }

match try_allocate_one<Node>() {
    None => { unit },
    Some(bundle) => {
        let OneBacking { allocation, raw } = bundle;
        let vacant = into_slot<Node>(raw);
        let life = lifetime_domain();
        let heap_head = loan_read(life) { |stable|
            initialize(
                vacant,
                Node { next: Option<ptr<Node>>::None, payload: u8(1) },
                stable
            )
        };
        let lexical_tail = Node {
            next: Option<ptr<Node>>::None, payload: u8(2)
        };
        let tail_ptr = loan_read(lexical_tail) { |r| ptr_from_ref(r) };

        let old_none = loan_read(life) { |stable|
            let root_w = ref_from_ptr(write, heap_head, stable);
            replace(root_w@next, Option<ptr<Node>>::Some(tail_ptr))
        };

        let seen = loan_read(life) { |stable|
            let root_r = ref_from_ptr(read, heap_head, stable);
            read(root_r@next)
        };
        match seen {
            None => { unit },
            Some(q) => {
                loan_read_ptr(q) { |tail_read| unit }
            },
        };

        let old_some = loan_read(life) { |stable|
            let root_w2 = ref_from_ptr(write, heap_head, stable);
            replace(root_w2@next, Option<ptr<Node>>::None)
        };

        let empty = loan_exclusive_read(life) { |ending|
            destroy(heap_head, ending)
        };
        let full_raw = erase_slot<Node>(empty);
        finalize_domain(life);
        deallocate(allocation, full_raw);
        unit
    },
}
```

この例は **actual-source design targetでありproduction/native実行実績ではない**。
本revisionで新たに認めるのは`ref_from_ptr(write,...)`、
`ref_name@link` mode-preserving projectionと、
`read(ref_name@link)` Copy current valueだけである。
fallible allocation、explicit root/domain、lexical tail ptr、
`match`、`replace`、`destroy`/raw return/finalize/deallocateは既存規則を再利用する。
`old_none`/`old_some`や`seen`はold Option value packageを保持するが、
persistent pointer valueそのものはrootのscoped refではなく、
ptr-origin/dependencyを洗浄せず保持する。
**generated refとそれに依存するvalueは各loan scope外へescapeできない。**

#### Required destructive/negative matrix (not executed tests)

| 試行 | 規則 / 結果 |
| --- | --- |
| `ref_from_ptr(read,p,stable)` + `read(r@link)` | read-only Copy、provenance保持 |
| `ref_from_ptr(write,p,stable)` + `replace(w@link,v)` | write permission証明時のみ、ordinary `Change(L)` |
| read-only root `r@link`→`replace` | **reject**、read→write amplification不可 |
| write rootだがbacking write permissionが無い | root ref生成を**reject**、domain stabilityだけでは不足 |
| ptrがdangling/EndRoot後・別incarnation/別BackingRegion | `ref_from_ptr`をreject、writeやfield projectionへ進まない |
| stableが別LifetimeDomain / absent / expired | `ref_from_ptr`reject、uncheckedで省略不可 |
| `ptr<H>@link` / implicit `*p` / arbitrary expr or nested `@` | profile外、ref acquisitionを迂回不可 |
| `r@payload` / `r@unknown` / incomplete H | reject、別source categoryへのfallback無し |
| `ref<read,H>`から`ref<write,Link>`への代入/変換 | reject、downstream write authorityをmintしない |
| derived link refをouter return/fieldへ保存 | reject、scope-dependent nonescape |
| live projected refを残し`destroy(heap_head)` | incompatible stability/end authority、reject |
| read current link, then conflicting `Change(L)` with surviving dependent ref/value | §13.5a effect/dependency check、必要ならreject |
| `None->Some`、`Some->None`、`Some(old)->Some(new)` | §26 old occurrence End / new fresh、fixed root/link preserved |
| known-disjoint payload sibling `Value(S)` | link-only `Change(L)`ではそのsibling factは保持 |
| second free / wrong BackingRegion / nonfull `Storage` | §3.2 existing affine/full-range rejection |
| actual emitted C guessed offset / host-injected write, copied lexical proxy | anti-gaming FAIL、semantic `ProjectionId`が唯一のfield authority |
| still-linked ptr token at EndRoot without live refs | ptr itself is nonblocking、unlink required by **product witness** not invented core error |
| richer source-valid ref projections beyond closed H/link | explicit backend unsupported / Deferred, not mislabeled unsafe |

本gateは**複数heap roots、heap→heap連結、owner transfer、detach、traversal、
recursive delete、general member/ref/ptr-base projection、implicit borrowing、
general loan syntax、FFI/C ABI/LLVM/layout、cJSON、new effects**を導入しない。
もし将来実装や独立reviewで§10/11/13/17/26のcore access/dependency invariantsを
変更しなければ正当化できない具体例が出たら、この候補をBLOCKしてCoordinationへ戻す。

### Draft 17.35 C332 SELECTED / BOUNDED — one live-original H u8 payload read-only source category

**Status: SELECTED / BOUNDED only where CURRENT_SPEC selects Draft17.35 following C340 independent Gate E.** This exact later category is an exception **only** to Draft17.25 §17.1's historical committed-link-only `ref@field` fence and negative `r@payload` row. The older rule and its negative matrix continue to describe all earlier/five-root/general categories. On earlier Draft17.34 branches this candidate is not selected and the old rejection remains authoritative.

~~~text
bounded_H_payload_read :=
    'read' '(' ref_name '@' declared_scalar_payload_field_name ')'
~~~

**Exact source eligibility and no authority amplification:**

1. **Only the already-selected mixed H+T unit.** Exactly one completed same-nominal H with exactly two declared fields: index 0 is the sole committed recursive `Option<ptr<H>>` link, index 1 is the sole exact core-`u8` scalar payload. Exactly one separate complete nonrecursive two-u8 Copy T nominal may coexist in the **same semantic unit**, with at most the **two static same-H fallible allocation sites** selected by §§3.2/16.3.8 and original H0/1/2 cleanup. Both H and T declaration ordering stays as §16.3.8. **This source exception does not apply to §3.2b's historic five-root/three-link H, multiple H/T types, a third H allocation site, other nominal shapes, general modules, or general ref/ptr projections.**
2. **No magic field spelling.** The field token must equal **the second declared scalar-u8 field label of that exact completed nominal H**, whether named `payload`, `priority`, `stamp` or another legal distinct name. Resolve by actual nominal identity, declaration index 1 and opaque fixed `ProjectionId`, not value bits, same-shaped other nominal or C17 offset. A non-H/unknown/incomplete/extra/foreign field or link field is **not** this new category.
3. **Genuine source-owned base authority.** `ref_name` must be a simple, in-scope, **live ordinary nonexclusive lexical binding with exact static type `ref<read,H>`**, not a raw `ptr<H>`, arbitrary expression, root value, escaped ref or read/write privilege conversion. It must already be legitimately source-issued from the **actual current live original H root** using its correct scoped existing stability evidence and **the same original governing LifetimeDomain D**, accessible initialized fixed layout, live BackingRegion/Allocation, valid provenance/incarnation/range/alignment/read permission, no conflicting loan or stale/current ValueFact. Existing `ref_from_ptr(read,p,stable_D)` may issue this ref only if §10.1 already proves all its preconditions; this clause does not create them. An existing `ref<write,H>` is not an implicit input to this category; a separately selected and valid explicit weakening to ref<read,H> is a different operation, not an amplification.
4. **Mode-preserving dependent child only.** The projected H child has its **existing dependent PlaceId/incarnation** under the same original root, original Domain/Backing, correct current child and ancestor ValueFacts, and scope/loan/hidden dependencies. The projected semantic type is exactly **`ref<read,u8>`**; no new independent root, owner, lifetime start, allocation, Domain, Storage, exclusive/noalias or write ref. §13.5a/§13.8 may reject invalidated or unknown dependencies and loans. Projection never authorizes EndRoot or write.
5. **Actual current Copy semantics, no effect.** `read(ref_name@declared_scalar_payload_field_name)` returns **one ordinary u8 Copy of that exact field's current semantic value package** and preserves relevant hidden dependencies; it does not assume a known literal, infer root from equal u8 bits or invent a different H original. It performs no Change/Reset/Option occurrence, no structural ownership transfer, no write, no new graph membership or acquired target. The current payload can causally drive an **already source-legal T Copy/policy computation** only if ordinary expression typing, value flow, borrower scope and all user-visible normal/error/teardown constraints truly hold. Loan-body result forwarding requires **§13.8 surviving result/current scope compatibility**; a Copy byte is not automatically dependency-free.
6. **Original failure/owner law unchanged.** On 0/1/2 fallible heap successes the original Allocation/Storage/Backing/Domain/nonCopy responsibilities remain exactly as before. Scope ref and any dependent value cannot survive incompatible EndRoot or borrowed stability end. Existing H link old/current/Occurrence and T's original/sibling/ValueFact/Change/old Copy are preserved. Unknown path/provenance/owner/domain/currentness must fail closed, not be proved by host scalar oracle.

**Link-selected back is a separate safety proposition, not an implicit new privilege.** To derive a back location from the actual front, its committed link must first be legitimately read under **front's own D**, then both `Option<ptr<H>>` arms must be source-checked; a copied `Some(back_ptr)` is a persistent location/provenance token, **not** a proof that back is live, linked by policy, or owns Allocation/Domain. An ordinary back root read ref can be obtained **only after** a true original back R/Allocation/Backing/current incarnation, **back's own D_back**, range/read permission and scope are independently established through the existing selected source. Only then may this narrow payload-read be applied. **General one-hop traversal, pointer dereference, source-visible graph membership authority, arbitrary payload helper/ABI, and new public receipt are NOT selected.** If the desired full P1263 user source requires any new broad mechanism, STOP and return to Coordination.

**Positive design sketch (not complete executable source or measured CHECK):**

~~~newlang
// success branch only: genuine original back root, back_ptr and its own D
let from_H = loan_read(back_domain) { |stable_back|
    let r = ref_from_ptr(read, back_ptr, stable_back);
    read(r@priority) // only if H declares priority as its second u8 field
};
// Use in selected T source computation only if normal result forwarding,
// all current/hidden dependencies and the active scopes really allow it.
~~~

**Required source-law / semantic negative foils (predictions, never executed here):**

| Case | Expected rejection |
| --- | --- |
| `ptr_H@priority`, direct H value local `h@priority`, foreign/incomplete/unknown nominal, unknown/third field, general `ref_expr@field`, nested `r@link@priority` | **SOURCE-PROFILE UNSUPPORTED**; this selected limited source rule does not admit broad ptr/ref/heap field paths |
| Retained Copy ptr after target EndRoot, same-address fresh incarnation, wrong D_front used for back, expired Domain/stability, invalid source pointer | **SEMANTIC REJECT** when invalid §10.1 condition proven; otherwise precision refusal, never safe access from `Some(ptr)` |
| `replace(r@priority,new_u8)` where r is ref<read,H>, read→write/exclusive or Allocation/Domain mint | **SEMANTIC REJECT**, mode-preserving read-only projection |
| ref/loan/current dependency escaping ended scope, conflicting Change or stale ValueFact | **SEMANTIC REJECT/precision** under §§13.5a/13.8, no laundering |
| Missing H0/1/2 cleanup, double owner consume, payload read when second allocation failed | **SEMANTIC REJECT** for actual affine/liveness violation |
| Same-byte foreign H root/field or same numeric PlaceId in independent world | reject or precision until exact original/ProjectionId/source owner proven |

**Review and STOP:** A new later P release must first demonstrate real source-issued checked field-ref/read and completely validated **read-only** owned evidence with origin/Domain/current/loan and all source branches, not merely lift the HEAP-LINK-FIELD-PROFILE guard or count read-only operations as phantom writes. No C17/natives before genuine independent consumer proof. New owner issuer, broad public proof, general pointer dereference/traversal, heap/ABI/CFG/lifetime change, unsoundness or uncontrolled TCB **STOP C**; this source-selection decision by itself supplies no P implementation authority. Author+ordinary-safe-caller UB-prevention audit/re-audit locality vs well-factored C remains **UNMEASURED**; M393 five-root HOLD, H1 #268 HOLD and Product GO #624 PAUSED remain.

### Draft 17.23 bounded fixed-field source profile

Draft 17.20では`.`で導入していたIssue #128のbounded Pair field sourceを、
Draft 17.22では`@`に置き換えた。
Draft 17.23では**同じ`@` grammarを維持したまま**、§16.3の
exactly completed bounded recursive nominal link fieldにsource eligibilityを限定拡張する。

先行するIssue #128のregistered AVS Pair shape:

```text
Pair {
    left: u8
    right: u8
}
```

については従来どおりのPair/u8 fieldsを認め、これに加えて
§16.3のexactly completed bounded recursive nominalのcommitted
`Option<ptr<Self>>` link field **だけ**を認める。
いずれもcurrent live direct lexical localをbaseとし、次の共通closed source mappingを
**Provisional** として固定する。

```text
bounded_fixed_field
    := local_name '@' field_name

bounded_copy_field_read
    := bounded_fixed_field

bounded_fixed_field_write_loan
    := 'loan_write' '(' bounded_fixed_field ')' loan_body
```

ここで:

- `local_name` はcurrent live in-scope ordinary lexical **direct local** bindingであり、
  static typeは(a)上記registered `Pair`、または
  (b)§16.3の**exactly completed** bounded recursive nominal `H`。
  static type `H` の判定はfield nameを検査する前に行う。
  incomplete header、別nominal、general generic typeはこのrouteへ入れない。
- `field_name` は(a)ではregistered Pairのdeclared fixed field
  `left` / `right`（各`u8`）、
  (b)ではexact completed `H` declarationの**committed recursive link field**
  （例`next`、exact type`Option<ptr<H>>`）に限定する。
  同`H`の`payload: u8`はfixed fieldだが**本source profileでは非許可**である。
- frontendはsource field spellingをcompleted nominal metadataのfield identityへ
  静的に解決し、opaque `ProjectionId`、fixed field identity/index、exact field type
  （`u8` または `Option<ptr<H>>`）を確定する。
  source field名やC ABI offsetをbackend semantic authorityとして渡さない。
- `@` は単一punctuationであり、operandはsimple current lexical local。
  nested `local@a@b`、arbitrary expression base、call result base、
  ptr/ref base、generic `T@foo`、unknown structural duck typingは本closed profileに含めない。
- `local.field`はfield readとして受理しない。`.`からfieldへfallbackしない。

#### Copy field read

expression positionの `local_name@field_name` は、target field current valueのordinary Copyを返す。
Pair/`u8`だけでなく、§16.3のcommitted linkの
`Option<ptr<H>>`も§16.3.5 / §26.4によりCopyである。
field place/incarnationやenclosing rootをconsumeしない。
result packageはfield current semantic value packageの通常のCopy semanticsに従い、
ptrのprovenance、hidden value/occurrence dependencies等を保持し、launderしない。
Copyした`Option<ptr<H>>`の`Some(p)`から得る`ptr<H>`は
target`H`のcurrent livenessを証明せず、safe ptr->refは§10.1を再度要求する。

#### ordinary write field loan

`loan_write(local_name@field_name) { |w| ... }` は、
enclosing local rootの§13.7 compiler-managed implicit governing identity / stability loanを使って、
body内に対象fixed field placeへのfresh ordinary `ref<write,T_field>` binding `w` を生成する。
`T_field`はPairならexactly `u8`、completed bounded Node linkならexactly
`Option<ptr<H>>`である。Node root全体へのwrite loanではない。

- generated capabilityは§11どおりordinary writeであり、exclusive / unique / noaliasではない。
- fixed fieldはindependent lifetime rootにならず、enclosing rootに従うexisting subobject incarnationを使う。
- bodyは§13.8の既存 `loan_body` と同じexactly-once lexical block。
- ref nonescape、scope-exit compatibility、unchanged normal-result forwardingは§13.8をそのまま適用する。
- Pairでの`replace(w,u8(...))`、Node linkでの
  `replace(w,Option<ptr<H>>::Some(p))` /
  `replace(w,Option<ptr<H>>::None)` は§17.4へ直接写像し、
  新しいmutation primitive・nullable ptr semanticsを導入しない。
- Node linkのwhole-sum replacementでは§26.7により
  `None->Some`、`Some->None`、`Some(old)->Some(new)`のいずれでも
  old conditional payload occurrence（あれば）をendし、
  new active payload occurrence（あれば）をfreshに開始する。
  固定Node root/link/sibling field自体のincarnationをend/recreateしない。
  `replace`のold-result semantic packageは従来どおり返され、
  surviving old occurrence/value dependencyが§13.5aに違反する場合はrejectする。

target field placeを`L`、enclosing fixed-shape Pairまたはcompleted Node rootを`R`、
known-disjoint sibling field（Nodeでは`payload`）を`S`とすると、
successful field replaceはexisting rulesにより:

```text
incarnation(R): preserved
incarnation(L): preserved
incarnation(S): preserved

Value(L): changes
Value(R): changes compositionally
Value(S): preserved
```

となる。

effectはexisting `Change(L)` であり、`Value(L)` またはoverlapするancestor `Value(R)` への
surviving dependencyとはconflictする。
known-disjoint sibling `Value(S)` dependencyは、LのChangeだけを理由にはconflictしない。

#### source category separation and no fallback

Draft 17.22ではsource punctuationがカテゴリを決める。
`simple_name@field_name` と `sum_type::variant_name`は
**互いに異なるclosed production** であり、
過去の`simple_name.member_name`共通candidate-resolutionを行わない。

```text
field route:
    local_name '@' field_name
    -> current in-scope live direct ordinary lexical local
    -> exact registered AVS Pair OR exactly completed §16.3 bounded H
    -> Pair left/right OR H committed recursive link (never payload)
    -> resolved opaque ProjectionId + exact type + Copy field read

sum constructor route:
    sum_type '::' variant_name ['(' expression ')']
    -> exact concrete closed nominal sum type
    -> its declared variant + exact arity
    -> nominal sum construction
```

- `@` routeは最初にbase lexical binding/static eligible category
  （registered Pairまたはexactly completed §16.3 bounded recursive nominal）を検査し、
  その後でfield existence / eligible fieldを検査する。
  Nodeについて`payload`またはunknown memberを指定しても
  categoryを取り消さず、`@` route内のdiagnosticとしてrejectする。
  unknown fieldでsum constructorやfuture member/receiver lookupへfallbackしない。
- `::` routeは最初にsum type categoryを検査し、
  その後でvariant existence/payload arityを検査する。
  unknown type/variant/arityでfield/receiver/ordinary function lookupへfallbackしない。
- `loan_write(local_name@field_name)`はbounded field designatorだけをoperandに取る。
  `loan_write(local_name::field_name)`、`loan_write(local_name.field_name)`や
  arbitrary place expressionを受理しない。
- `name`が同spellingのvalue-localとsum typeの両方に解決される場合でも、
  `name@left`はfield candidateだけ、
  `name::Some(v)`はsum type candidateだけを検査する。
  source category間のambiguous dotted errorやvalue-first/type-first precedenceは不要。
- `name.foo`はこのprofileのfixed-field expressionでもsum constructorでもない。
  将来のreceiver-call方向に予約するが、このrevisionではそのadmissionを追加しない。
- `@`はimplicit dereference / auto-borrow / nonexclusive ref amplificationを意味しない。
  完全にresolvedされたbase binding identity + field ProjectionId + field typeを
  semantic/checked representationに渡し、C offsetやtokenのbackend再解析は認めない。

以上はdirect Pair one-level fieldと§16.3 bounded `H` link-only one-level field /
existing closed sum constructorの区別だけであり、
general methods、`ptr@field`、`ref@field`、nested/general member expression、
module-qualified source、ADLやoverload rankingを導入しない。

#### Draft 17.23 Node link source / lexical ptr-root composition

```newlang
struct Node {
    next: Option<ptr<Node>>,
    payload: u8,
}

let tail = Node{next: Option<ptr<Node>>::None, payload: u8(2)};
let tail_ptr = loan_read(tail) { |r| ptr_from_ref(r) };
let head = Node{next: Option<ptr<Node>>::None, payload: u8(1) };

let old_none = loan_write(head@next) { |w|
    replace(w, Option<ptr<Node>>::Some(tail_ptr))
};

let link_copy = head@next;
let observed = match link_copy {
    None => { unit },
    Some(q) => {
        loan_read_ptr(q) { |tail_read| unit }
    },
};

let old_some = loan_write(head@next) { |w|
    replace(w, Option<ptr<Node>>::None)
};
```

これは**将来の2 lexical-root topology source witness**であり、
新field mappingをCoordinationがACCEPTした場合にabstract machine上で
構成可能な最小例を示す。**current production compiler/backendで実行確認した例ではない**。

- **already normative:** §16.3 Node exact declaration/completion/construction、
  §26 `Option<ptr<Node>>::None/Some`、`match`、`Copy`、
  §13.7/§13.8 generic local-root `loan_read(tail)`、
  §10.2 `ptr_from_ref`、§10.1 `loan_read_ptr(q)`のliveness/provenance/stability要求。
  ptr tokenは参照loan bodyを抜けても保持できるが、tailがcurrent liveであり
  implicit governing identityをcompilerが再立証できるときだけ再loanできる。
- **newly source-admitted by this candidate:** `head@next` Copy readと
  `loan_write(head@next)`というlink fixed-field ordinary write loan。
  `replace` / `Change(L)` / `Reset`は**新規semantic mechanismではない**。
- **production catch-up only (not authorized here):** completed Nodeの
  generic `loan_read` / `loan_read_ptr`で残るproduction-only u8 fence、
  Node link Copy/write checked evidence、required source tests、backend topology execution。
- **still Deferred / excluded:** raw allocation/new lifetime root construction、
  backend recursive Node lowering/Checked-C、general member/ptr-base `@`、
  Node payload field source projection、FFI、cJSON。

`tail`のEndRoot後や同じlocationでfresh `tail` incarnationが開始した後も
old `tail_ptr` tokenの保持・linkへのCopy格納そのものはptr値としてあり得るが、
`loan_read_ptr(tail_ptr)`によるold targetの再取得は§10.1でrejectする。
ptr existenceやlinkが`Some`であることからcurrent target livenessを推論しない。

#### Draft 17.23 bounded destructive source/semantic obligations

| ケース | 期待結果・既存根拠 |
| --- | --- |
| Pairの`p@left`/`loan_write(p@left)` | canonical Pair/u8 sourceを保持 |
| exactly completed current `head@next` | declared link `Option<ptr<H>>`のordinary Copy、正しいopaque ProjectionId |
| `loan_write(head@next)` | `ref<write,Option<ptr<H>>>` ordinary / non-exclusive、escape不可 |
| `head@payload` / `head@unknown` | Nodeはeligible baseでもfieldが非許可、reject、fallback無し |
| wrong base / incomplete header | eligible lexical local/static type/completion以前でreject |
| `a@b@c` / ptr- or ref-base `p@next` | closed one-level direct-local profile外、reject |
| old `head.next` / `loan_write(head.next)` | `.` はreceiver予約、field routeにfallbackせずreject |
| value-only `head::next` / `loan_write(head::next)` | `::`はsum constructor専用、reject |
| same spelling value-local+sum type | `@/::` punctuationでcategory分離、field/variant名が失敗してもcross fallbackしない |
| `Option<ptr<H>>::None/Some(p)` | §26.3の既存closed sum constructor、そのまま |
| `None -> Some` | link/root incarnation保持、fresh conditional payload occurrence |
| `Some -> None` | link/root incarnation保持、old payload occurrence End |
| `Some(old) -> Some(new)` | link/root incarnation保持、old occurrence End + fresh new occurrence（same variantでも） |
| surviving old `Occurrence`-dependent ref | ending occurrenceを必要とする外部refがsurviveすれば§13.5a/§26でreject |
| old copied `ptr<H>` token | ptr provenance/target identityを保持、link値の変更だけではtarget lifetimeを終えない |
| target EndRoot後のstale ptr | dangling tokenの保持自体は許し得るがsafe reacquisitionは§10.1でreject |
| same location fresh target incarnation | stale ptrはfresh incarnationを指すことにならない、§10.1でreject |
| active `Value(L)` / `Value(R)` dependency | linkへの`Change(L)`とoverlapならconflict |
| known-disjoint payload `Value(S)` dependency | link`Change(L)`のみではconflictしない |
| loan-generated link ref escape / invalid result | §13.8のnonescapeとscope-exit forwardingによりreject |
| `loan_write(head)` aggregate-root | §13.8 bounded write-root u8 profileにより未許可 |
| bad recursive declaration / failed field completion | §16.3 registration transaction rollback、partial headerやtyped field evidenceを残さない |

このmatrixは新しいptr dereference privilegeやlifetime/occurrence authorityを導入しない。
semantic checkerはfield identityとsource range、current value facts、dependency、
current root provenanceを検証し、旧dotted shared candidateのresolutionを再導入しない。

### Draft 17.33 bounded name-independent two-u8 nominal direct-field source（候補・§17.23 Pair部分の限定更新）

前節のDraft17.23ではregistered `Pair/left/right` と独立のcompleted recursive H committed-linkがactual-source対象だった。本revisionは**Pair側の名前条件だけ**を次のclosed categoryへ置換する。Draft17.23のH link（payloadは不許可）、Draft17.25の`ref<read/write,H>@link`、Array4の特別sourceはそのまま維持する。ここで示す規則は`CURRENT_SPEC.md`が本Draft17.33を選択するbranchでのみ有効であり、以前のDraft17.32の暗黙の拡張ではない。

```text
bounded_two_u8_nominal_decl(T) :=
    complete nonrecursive ordinary nominal T with exactly 2
    distinct declared field names, each of exact core type u8,
    and derived Copy and Discardable properties

bounded_two_u8_field := local_name '@' declared_field_name

bounded_two_u8_copy_read := bounded_two_u8_field

bounded_two_u8_write_loan :=
    'loan_write' '(' bounded_two_u8_field ')' loan_body
```

- `local_name`はsame semantic unit内で静的型がexactly Tである**current live / Available / in-scope direct lexical local**。元の一つのindependent lexical rootに既存のimplicit governing identityがあり、他のlexical rootや同形foreign nominalをbaseにしてはならない。nominalの**completionと非再帰性**はfield labelを調べる前に確定する。incomplete header、recursive Hの別field、Array、generic、nonCopy/nonDiscardable、3個以上/1個だけ/非u8のfieldをこのcategoryに追加しない。
- `declared_field_name`は当該T自身の**二つの互いに異なる宣言済みfield label**のexact match。field spellingが`left/right`である必要はない。field identityは**(exact nominal T, fieldの宣言index 0または1)**であり、`struct Route {channel:u8,marker:u8}`では`route@channel`がindex 0、`route@marker`がindex 1。named aggregate initializerのsource順が宣言順と異なっても§16.2どおりfield名で意味論的に対応付ける。別nominal `Other`が同じ二field layout/名前/整数値を持っても、Tへstructural cast、同一original rootとしての扱い、field provenanceの輸入をしてはならない。
- 既存のstatically resolved opaque projection、nominal/type、base binding、元parent PlaceId/incarnationと従属child PlaceId/incarnation、現在のroot/child ValueFactと型を、**元sourceから機械的に発行**する。fieldは独立したroot、別Allocation、別Domain/BackingRegion claimを生成しない。Copyで別のlexical record valueを受けた場合、その受け手の本物のplacementに**別の**root/child/incarnationsを形成するのであり、元root権限をCopyして再利用しない。source field spellingやC offset、値の一致だけをauthorityとしない。
- `local@field`のreadは、そのcurrent childのexact `u8` value packageの**ordinary Copy**である。enclosing rootは消費しない。value/occurrence dependenciesを消去せず、現在性／loan conflictが証明不能なら既存§13.5a・§17ルールに従って拒否/precision制限する。
- `loan_write(local@field){|w|...}`はそのchildに限る**fresh ordinary nonexclusive `ref<write,u8>`**をexactly-once lexical scope内で提供する。readからのwrite格上げ、exclusive/noalias/lifetime-end、ref escape、呼出者へ未証明の隠れた事前条件転嫁は禁止。終了までoriginal root/fieldのcurrentness、incarnation、valid access/scopeを維持する。通常の`replace(w,new_u8)`は現在の旧Copyを返し、`Change(child)`によってchildとancestorのcurrent factsを更新し、元root・二fieldのincarnationsとknown-disjoint sibling value/current factは維持する。後続readは新しいchild factに基づく。`swap`や任意のfield partial moveはこの追加source選択ではない。
- このsource categoryは**宣言を登録した同一semantic unitのordinary registered-function bodyと、そこから適法に作るsource fragmentの双方**で一貫して有効とする。function-unitだけの特別なPair名whitelistやfragmentだけの隠れた別規則を設けない。checkerの保持するroot/child/index/ValueFact/Change事実と、後続owned検査やC17 emitterの適格性は別のgateであり、**後者が検証できないsource形はC17前にfail closed**とする。語義上はindex 0/1の両fieldへwrite可能だが、P #671単独の有限native実測はindex 0のwrite一回・後続両field Copy readだけだった。独立R #675は別sourceのindex 1 writeをstrict C17/nativeで確認したが、複数nominal/rootsの一般C17実行や広いbackend証明は成立していない。

**限定sourceの拒否義務（本節は実テストのPASS宣言ではない）:** unknown/duplicate field label、initializerの欠落・重複・wrong type、same-layout foreign nominalの混同、declared order/indexのすり替え、ended root/childや旧incarnation、stale/foreign ValueFact、parent-child/root付替え、間違ったsibling currentness、scoped refのescape、read→write promotion、scope外・unknown dependency、resource/OOM partial issuanceを受理しない。別のsource category（Node H、ptr/ref、sum、receiver）へ黙ってfallbackしない。誤ったroot/child証拠があるならC17へ進めず、authentic sourceを起点にした負例/rollbackと必要な独立検証の対象とする。

**§28.6とValue Strategy §1.1の保留境界:** v0は依然**one visibility domain**。このnominal fieldを安全に書けることは、future libraryのhidden invariantを合法writerが壊せない証明ではない。将来のdefining-module-private field projectionではnamed construction/destructuringを含めた同一representation visibilityを強制する方向を**KEEP**し、public/transparent opt-inの別裁定を可能にする。一般ordinary-safe APIとその全safe-reachable states（正常/失敗/teardown/reentrancy/FFI）におけるUB防止監査局所性は**未実証**。public read/writeを自動的なrepresentation privacyやProduct GOとして扱わない。

## 17.2 ptr field projection

```text
ptr<Pair> -> ptr<A>
```

は safe typed location derivation とする。

元 ptr が dangling でも projection 自体は location token の導出として可能。
derived ptr は元 object move に追従しない。

projected ptr は元の location derivation を semantic provenance として保持する。
fixed field / native-array elementへのprojectionは、そのsubobjectを独立 lifetime rootにはしない。
従って projected ptr を持つこと自体は、safe `take` authorityを生成しない。

## 17.3 partial aggregate construction

**Deferred**

v0 safe coreでは、uninitialized `slot<Pair>` からfield `slot<A>`等をprojectionして
fieldだけを`initialize`するoperationを提供しない。

特にDraft 15までのconceptual:

```text
pair_slot.with_field(.a) { |a_slot|
    initialize(...)
}
```

はv0 core semanticsから削除する。

理由は、`initialize` がfresh lifetime-rootを開始するという§14の意味と、
完成後のfixed fieldがindependent lifetime rootではないという§3.6 / §14.4の意味を
追加transition無しで両立できないためである。

ordinary safe constructionは§16.2のwhole semantic value + whole `initialize`を用いる。
dynamic container / runtimeのpartial occupancyは§15のauthority-preserving rooted dynamic-region bridgeを用いる。

FFI / localized `unchecked` codeがuninitialized aggregate storageの一部bytesを書き換えること自体は、
field subobject lifetime-startまたは`PartiallyLiveAggregate` stateを意味しない。
§14.1のfuture extension pointでcomplete typed rootを開始する条件が成立するまでは、safe coreから見たtyped occupancyはemptyのままである。

## 17.4 replace / store / swap

**Provisional**

`ref<write,T>` を通じてlive objectの **current semantic value package** を更新できる。

Draft 9以降の `replace` / `store` をobject lifetime-ending operationではない
**lifetime-preserving value transition** とする判断は維持する。Draft 12ではvisible valueだけでなく、
§13.5aのhidden dependencyもcurrent semantic value packageの一部としてtransitionする。

target object incarnationとgoverning `LifetimeDomain` は維持する。
fixed-shape aggregateではfixed field/subobject incarnationも維持する。

operation legalityは§13.5aのsurviving-dependency ruleに従う。

### replace

conceptual operation:

```text
replace(
    destination: ref<write,T>,
    new_value: T
) -> T
```

transition:

```text
before:
    place P
    incarnation = O
    current value = old

replace(P, new)

after:
    place P
    incarnation = O      // preserved
    current value = new

result:
    old
```

observableなempty stateは存在しない。

old semantic value packageはresultへtransferされ、
new semantic value packageは同じlive placeへtransfer-inされる。

conceptually:

```text
before:
    Current(P) = (old, D_old)
    Deps(new)  = D_new

after:
    result     = (old, D_old)
    Current(P) = (new, D_new)
```

old packageはresultとしてsurviveするため、old packageがtarget current value/occurrence等にblocking-dependentなら
そのdependencyは`replace` transitionをblockし得る。

`replace` はlifetime-ending operationではないため,
targetに対するexclusive refやexclusive LifetimeDomain authorityを要求しない。

old value responsibilityをcallerへ返すため、
`T` がnon-Discardableでも使用できる。

返されたold valueは通常のCopy / non-Copy / Discardable ruleに従う。

### store / overwrite

conceptual operation:

```text
store(
    destination: ref<write,T>,
    new_value: T
) -> unit
```

はvisible value semanticsとしてconceptually:

```text
old = replace(destination, new_value)
discard(old)
unit
```

と等価である。

ただしdependency-survival checkingでは、一度独立した`replace` resultを成立させてからdiscardするliteral desugaringではなく、
old packageを外部へ返さず終了させる **一つのstore transition** として扱う。

```text
before:
    Current(P) = (old, D_old)
    Deps(new)  = D_new

after:
    old package ended/discarded
    Current(P) = (new, D_new)
```

従ってold package内部だけに含まれ、store後へsurviveしないdependencyは、そのold package自身のoverwriteをblockしない。
incoming `new_value`、外部alias、他place等に同じdependencyがsurviveする場合は通常どおりconflictする。

従ってstatic applicability condition:

```text
Discardable(T) == true
```

を要求する。

これはruntime checkではない。

generic `T` はDiscardableと仮定できないため、
unconstrained generic bodyでは通常 `store(ref<write,T>, value)` を使用できない。

### swap

conceptual operation:

```text
swap(
    a: ref<write,T>,
    b: ref<write,T>
) -> unit
```

は二つのcurrent live `T` placeの **semantic valuesだけ** を交換する
lifetime-preserving transitionである。

argument expressionは通常どおりleft-to-rightに評価する。
両refの評価後にreferent relationを確定し、その後swap transitionを行う。

#### same place

`a` と `b` がsame current `T` object/placeを参照する場合:

```text
swap(a, b)
```

はsemantic no-opである。

- current valueは変わらない
- object/subobject incarnationは変わらない
- conditional occurrenceは終了しない
- `Change` / `Reset` effectを生じない

compilerがsame-placeを証明できない場合、effect checkingでconservativeに
distinct-placeの場合を含むmay-effectとして扱ってよい。

#### distinct places

`a` と `b` がdistinctなら、§3.5のsame-or-disjoint invariantにより
二つのcurrent live `T` object/subobject byte rangesはdisjointである。

conceptually:

```text
before:
    place A
        incarnation = OA
        current value = va

    place B
        incarnation = OB
        current value = vb

swap(A, B)

after:
    place A
        incarnation = OA      // preserved
        current value = vb

    place B
        incarnation = OB      // preserved
        current value = va
```

observableなempty / uninitialized / partially-live intermediate stateは存在しない。

各target object/subobject incarnationおよびそのplace側のgoverning lifetime relationは維持する。
visible semantic value、identity / authority / provenance-bearing component、hidden dependencyは
一つのsemantic value packageとして通常のvalue transfer semanticsに従って相手placeへ移る。

conceptually:

```text
before:
    Current(A) = (va, Da)
    Current(B) = (vb, Db)

after:
    Current(A) = (vb, Db)
    Current(B) = (va, Da)
```

両old packageは相手placeへsurviveするため、swapがinvalidatesするfactへのblocking dependencyを
同じswapで移動することを理由にconflictから除外してはならない。

`swap` は:

- `Copy(T)` を要求しない
- `Discardable(T)` を要求しない
- exclusive refを要求しない
- exclusive `LifetimeDomain` authorityを要求しない
- target lifetime rootを終了しない

従ってunconstrained generic `T` に対して使用できる。

#### fixed aggregate / conditional descendants

`T` がfixed-shape aggregateなら、各target placeのfixed field/subobject incarnationも維持する。
existing ptr/refはそれぞれsame field/subobject placeを指し続け、swap後のnew current valueを見る。

一方、whole-value swapによってcurrent sum value等が変わる場合、
old conditional descendant occurrenceは終了し、必要ならfresh occurrenceが開始する。
従ってdistinct-place swapは各targetに通常の`Change` / `Reset` semanticsを適用する。

#### not a concurrency atomic

`swap` の「一つのsemantic transition」は、future multithreadingにおけるhardware / synchronization atomicityを意味しない。
v0はsingle-threadであり、future threadingでは別途data-race / synchronization ruleを定める。

### aliasing ordinary refs

ordinary `ref<read,T>` / `ref<write,T>` はplace capabilityであり、
`replace` / `store` / `swap` のためにexclusiveである必要はない。

same placeを指すordinary refsがliveでも、
semantic-dependency conflictが無ければreplace/store/swapに使用できる。

single-thread v0ではstrict evaluation orderに従う。

```text
r_read  -> P
r_write -> P

replace(r_write, new)
read(r_read)
```

では `r_read` はreplace後もsame place `P` を参照し、
new current valueを見る。

future concurrencyでは別途synchronization ruleが必要である。

### surviving semantic-dependency conflict

targetまたはoverlapping placeのsemantic identity / occurrenceに依存するsemantic value packageがある場合、
`replace` / `store` / `swap` 等がそのdependency sourceをpreserveするか、
またdependent packageがtransition後へsurviveするかを判定する。

preserveできるoperationは許可できる。
dependency sourceをinvalidateしてもdependent packageが同じatomic transition内でunconditionally ended/discardedされるなら、
そのpackageだけに含まれるdependencyはpost-transition conflictを生じない。

一方、result / another place / outer memory / external alias等へsurviveするdependencyは通常どおりconflictする。

例:

- `State.domain` current domain identityへのdependency
- sum active payload occurrenceへのdependency
- lexical backing scopeへのdependency

このruleは§13.5aのsemantic value package / surviving-dependency relationを用いる。

### fixed aggregate

fixed-shape aggregateのwhole-value replace/store、およびdistinct-place whole-value swapでは:

- enclosing object incarnationを維持
- fixed field/subobject incarnationを維持
- existing field ptr/refはsame field placeを指し続ける
- replace/store/swap後はnew field current valueを見る

とする。

whole-value replace/store/swapはfixed field lifetimeを終了させない。

### address-sensitive values

v0はgeneric move / replace / swap時に:

- self pointer
- interior pointer
- intrusive structure link
- external registry
- callback context containing own address

等を自動修復しない。

semantic value内部のptrはvalue transfer前のaddressを保持したままであり、
replaceでold valueを返した場合も、swapでvalueを相手placeへ移した場合も、その内部ptrを自動retargetしない。

これはv0における意図的なabstraction boundaryである。

address-sensitive semantic invariantを守るlibraryは:

- physical address-sensitive objectをstable backingに置く
- logical handle / registry indirectionを公開する
- relocation時に既知のself/interior/link/registry stateを明示fixupする
- raw address handleを公開する場合は、relocationによるinvalidationをAPI contractとして明示する
- 必要な箇所だけlocalized `unchecked` boundaryを設ける

等で管理する。

重要:

> address-sensitive representation自体をunrestricted first-class by-value `T` としてcallerへ渡した場合、
> library APIだけではgeneric move / `swap` を完全には封じられない。

v0はone visibility domainであり、さらにwhole-value `swap` はfield visibilityを必要としないため、
representation hidingだけをstable-address invariantのenforcement mechanismとして扱ってはならない。

v0はPin / Unpin / nonreplaceable / nonmovable / nonswappable property / relocation traitを導入しない。
stable-address invariantをordinary safe abstractionとしてenforceしたい場合、
physical object自体をunrestricted movable client valueとして公開しない設計を優先する。

ただしstale `ptr<T>` はdereference authorityではない。
safe ref creationには従来どおりcurrent liveness / provenance / domain stabilityのpreconditionが必要である。

### evaluation order

memory value updateは§7のevaluation orderに従う。

destinationを評価した後、RHS / `new_value` の評価を完全に終え、
その時点のdestination current valueとnew valueをatomic semantic transitionとして交換する。

同じplaceへのaliasing mutationがRHS中に発生しても、
single-threadではこの順序によりdeterministicである。

`swap(a, b)` は `a` expression、`b` expressionの順に完全に評価し、
両referentを確定した後にsame-place no-opまたはdistinct-place exchange transitionを行う。

### sum type

payload sum typeではwhole-value replace/store/swapによりconditional payload subobject lifetimeが変化し得る。

whole-sum transitionでは:

```text
parent sum root incarnation:
    preserved

old active payload occurrence:
    ends

new active payload occurrence:
    begins fresh if the new variant has a payload
```

とする。

これはold/new variantが同じ場合も同様である。

payload自身への`replace(ref<write,Payload>, new)`では payload occurrenceを維持しcurrent semantic valueだけを更新する。

distinctな二つのwhole sum placeをswapする場合、各sum root incarnationは維持するが、
各placeのold active payload occurrenceは終了し、swap後のcurrent valueに応じてfresh occurrenceが開始する。
同一sum placeのswapはno-opなのでoccurrenceも維持する。

詳細は§26。

---

# 18. function

## 18.1 ordinary function

Draft 17.13で、ordinary **non-generic** function declarationのexact closed source profileを次に固定する。

```text
ordinary_function_decl :=
    'fn' function_name '(' [parameter_list] ')' '->' result_type lexical_block

parameter_list :=
    parameter (',' parameter)*

parameter :=
    parameter_name ':' parameter_type
```

ここで:

- `fn` はこのtop-level declarationを導入するstructural source wordであり、§21.8のcurrent structural reserved setに属する。
  lexer-wide keyword token classは要求しないが、exact spelling `fn` をordinary lexical nameとして導入してはならない。
- `function_name` / `parameter_name` はordinary lexical source nameであり、
  §4.9のdistinguished spelling `unit` および§21.8のcurrent structural reserved set
  `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` を使用できない。
- parameter nameは同一function signature内で互いにdistinctでなければならない。
- zero parameterはexactly `()`。
- parameter listのtrailing commaは本closed profileでは許可しない。
- `:` は独立punctuationであり、通常のtoken間whitespaceは意味を持たない。
- `->` は隣接した `-` tokenと `>` tokenからなるcontextual two-character punctuator。
  `- >` はresult arrowではない。
- `parameter_type` / `result_type` はsurrounding v0 type source profileで表現可能なtype formであり、
  本profile自身はfunction type parameterを導入しない。
- result typeは常にexplicit。unit-result functionも `-> unit` と書く。
- declaration bodyはexactly §19.1の `lexical_block`。
- closing `}` の後にdeclaration semicolonは付けない。
- `fn f<T>(...)` のようにfunction nameの直後へgeneric parameter listを置くformは本closed grammarに含めない。

代表例:

```text
fn ping() -> unit {
    return unit;
}

fn id(x: Token) -> Token {
    x
}

fn exchange(a: ref<write,Token>, b: ref<write,Token>) -> unit {
    swap(a, b);
}
```

ordinary function declarationは§28.2のsingle ordinary lexical namespaceに属する
**top-level declaration**であり、§19.1 lexical blockの `block_item` ではない。
従ってnested/local `fn` declarationは本profileに含めない。

本profileだけのためにgeneral-purposeな全declaration category用
`compilation_unit := item*` source grammarを固定しない。
implementationは一つまたは複数のphysical source inputからtop-level ordinary function declarationsを収集してよい。
semantic unitへの所属とvisibilityは§28に従う。

Within the ordinary product source category, §16.4 supplies the exact by-value parameter/result type positions for eligible plain or concrete applied products. Existing ordinary evaluation, fresh formal and scope/exit semantics apply.

### ordinary function declaration visibility

同じv0 semantic compilation unitに属する本profileのordinary function declarationについて、
**function nameとexact signatureはordinary function bodyのname resolution / definition-time checkingより前にsemanticにavailable**
であるものとする。

従ってsource / physical file上のdeclaration順序に関係なく:

```text
fn first(x: A) -> B {
    second(x)
}

fn second(x: A) -> B {
    ...
}
```

の `second` はordinary lexical functionとしてresolveする。

implementationはliteral two-pass parserを要求されない。
predeclaration table、whole-unit collection、lazy declaration discovery等、
observable name-resolution semanticsが同値な方式を使用してよい。

visibilityをphysical file path / file input order / textual declaration-before-useで変えてはならない。
本profileはprototype / forward-declaration-only source formを持たない。

same semantic compilation unitのordinary lexical namespaceに同じ `function_name` を導入する
二つのordinary function declarationは、parameter/result signatureが異なってもduplicate-name errorである。
v0はordinary function overload set / overload rankingを導入しない。

既に同じordinary lexical namespaceへ成立している別categoryのtop-level ordinary declarationと
同じnameを導入する場合もname collisionである。
その別categoryのsource declaration grammar自体を本節で新たに固定しない。

§21.7のassociated-function setはordinary lexical namespaceとは別candidate sourceなので、
associated set内に同じspellingのfunctionが存在しても、それだけでordinary declarationのduplicateとはしない。
本profileの `fn` declarationをassociated setへ暗黙registrationしてはならない。

self / mutual recursionについてもname visibilityは同じである。
例えば:

```text
fn recur(x: Token) -> Token {
    recur(x)
}
```

のcallee nameはself declarationへresolveする。
recursive SCCのsummary / dependency analysisは§13.5cに従う。
特定compilerが必要なfixpoint/precisionをまだ実装していない場合、
soundnessのためanalysis-precision rejectionしてよいが、
そのimplementation limitをsource-level name-resolution failureまたはrecursion禁止ruleとして扱ってはならない。

上記declarationの parameter は semantic には fresh initialized value binding である。

parameter type 自身が caller から callee へ渡すものを表す。

例:

- `T`: value
- `ptr<T>`: persistent location token
- `ref<read,T>`: scoped read capability
- `ref<write,T>`: scoped write capability
- affine authority: authority value

## 18.1a Draft 17.27 bounded ordinary known-call typed-owner applicability

**Selected closed source/semantic clarification (Issue #194; core authority laws unchanged).**
This clause applies only to a top-level ordinary non-generic, nonescaping, known-direct-called
`fn` in the same single semantic compilation unit as the Draft17.26 §3.2 two-H
source profile. Its function has **exactly** three authority-related parameters
of static types `ptr<H>`, `Allocation`, `LifetimeDomain` (names may differ),
returns `unit`, creates no additional allocation/root, and only (optionally)
performs a same-D bounded scoped read reloan before the already selected
`loan_exclusive_read(d) -> destroy(p, ending) -> erase_slot<H>(empty) ->
finalize_domain(d) -> deallocate(a, full_raw)` sequence. Here `H` is the
one §16.3 completed bounded recursive nominal. No recursion, indirect call,
forwarding of these obligations, early transfer/escape of the received
non-Copy authority, or further source category is selected by this clause.
The two `try_allocate_one<H>()` sites remain solely in the §3.2 nested
`main` profile; this receiver has zero allocation sites.

**Independent definition-time check remains mandatory.** The compiler registers
the ordinary declaration/signature under §18.1, then independently checks its
body with fresh **uncorrelated** symbolic parameter value packages. It must
type-check all operations, consume non-Discardable parameters on every normal
exit, reject local ref/dependency escape, invalid ordering and inherently
invalid operations, and derive the exact body-sensitive post-state. It must
**not** invent a live root, root/backing/domain equality, permission,
provenance, Storage, or owner value from the three parameter types or from
a hypothetical favorable caller. When a selected operation's otherwise valid
applicability cannot yet be discharged because of the **input relations
between these three symbols**, the definition checker may conditionally
derive and retain the following finite, compiler-inferred relational entry
requirements **rather than claiming that they are already true**:

```text
p : Param(ptr<H>), a : Param(Allocation), d : Param(LifetimeDomain)
O : the one currently live complete typed H root referred to by p
R : the existing live BackingRegion that contains exactly O's full H occupancy
D : the existing governing identity of O
RequiredAtEntry(p,a,d):
  p has valid current O provenance / incarnation, range and needed access
  O is governed by the same D carried by d
  R is the identical backing region carried by a
  full-range typed occupancy is unique; no simultaneously available raw claim
  ordinary/exclusive loan and hidden dependency scopes are compatible
  exact EndRoot -> empty slot -> full original R Storage recovery is provable
  a and d are the original available nonCopy affine authority values
```

These are **obligations**, not assumed facts, minted identities, values,
implicit `unchecked` or a signature-only safe precondition. The independent
checker proves the receiver body *conditionally* under them by applying the
existing §3, §10–14, §18.2–18.8 and §23 primitive rules in strict source order;
an unprovable body step not expressible by exactly these entry requirements,
an inconsistent requirement set or an unfulfilled normal-exit/escape obligation
must reject the **definition**. The compiler records the obligations and exact
relative post-state with the checked definition; no unrelated ordinary
functions acquire generalized typed-owner caller requirements by analogy.
Definition-time checking is never replaced by checking only one good call.

**Every actual known direct call is a separate mandatory proof.** After
left-to-right argument evaluation and the §18.2 consume/copy rules, but before
admitting callee execution, the compiler substitutes the actual
argument/provenance/root/region/domain and current memory/dependency relations
for `p,a,d` in `RequiredAtEntry`. It must prove **every predicate** from
the actual source-founded caller state. Unknown/may-set, numeric-address
coincidence, same static types, different BackingRegion/domain identities,
stale object incarnation, live conflicting loans, or a missing full-range
occupancy/recovery proof do **not** discharge any predicate. Reject the call
before backend whenever proof fails. Every call site in the semantic
compilation unit is checked; no unchecked human assertion may satisfy the
ordinary safe call. A compiler may conservatively reject a source-valid
call when it lacks precision, but may not treat the absence of proof as
success. In particular, the exact same-typed calls
`release(ptr_h, allocation_t, life_t)`,
`release(ptr_t, allocation_h, life_t)` and
`release(ptr_t, allocation_t, life_h)` must reject whenever the original
two distinct `H_h/H_t` roots are live.

For a proven matched `release(ptr_t, allocation_t, life_t)`, the
caller consumes the **existing** nonCopy `Allocation_t` and
`LifetimeDomain D_t`; the Copy `ptr_t` carries a location/provenance
token only. Fresh callee *parameter binding incarnations* receive the
value-owned original R_t / D_t identities; they do **not** create a new
heap root or retarget `ptr_t`. The separately placed current O_t remains
live until the receiver's existing exclusive same-D EndRoot, followed by
the **same** recovered full-R_t Storage claim, D_t finalization and
matching A_t deallocation, exactly once. No usable caller A_t/D_t remains.
The callee post-state, including `EndRoot(O_t)`, consumed authority,
cleared current lifetime/occupancy and retained stale-safe-pointer
restrictions, is substituted back to the caller under §13.5c/§18.7–18.8.
Earlier `Change`/`Reset` from the caller's `Option<ptr<H>>` link
detach concern only the head link occurrence; they neither produce nor
transfer the tail owner, and cannot be laundered through this call.

The three §3.2 fallible worlds remain distinct: first `None` has
zero roots/grants/release; second `None` cleans up only head once
without calling receiver; both `Some` permits the proven call to
release only tail in the callee and independently releases head in
the caller. No authority is imported from an unreachable branch.

**§20.4 boundary.** This is a *compiler-proven application condition*
for an ordinary safe direct call, not a human-proof contract or permission
to expose arbitrary `ptr/Allocation/LifetimeDomain` triples as a
universally safe API. The compiler must preserve and, on failure,
diagnose the inferred relational obligations. It is analogous only
in *proof strategy* to §24.1b's bounded `RawDefined` caller
requirements: raw definedness neither grants typed lifetime-ending
authority nor authorizes this clause outside its closed profile.
No source-visible `requires`, effect, lifetime or ownership annotation
is introduced. No generalized owner package, separate compilation,
callback/fnptr, receiver syntax, other dynamic root, general allocator,
implicit destructor/RAII, raw-to-typed reconstruction or FFI is implied.

## 18.1b Draft 17.28 bounded live-tail nonCopy result carrier and known return

**Candidate selection (Issue #203; unmerged):** Extend **only** Draft 17.27
§3.2's same-H two-static-fallible-site, one semantic compilation unit profile by
one additional top-level known-direct ordinary NON-generic producer:
fn detach_and_return_tail(
  head_link: ref<write,Option<ptr<H>>>,
  p:ptr<H>, a:Allocation, d:LifetimeDomain
) -> LiveTail.
It allocates zero H roots, never ends O_t/D_t/R_t and contains no
ref-dependent result, recursive/indirect/escaping call or extra allocation.
It first uses the **existing scoped head write-ref** to replace the current
H_h.next Some(p) by None; then returns the complete LiveTail value. The
separate head link ref is derived from live O_h under a D_h-scoped write
reloan. Neither original head Allocation_h nor head Domain D_h is passed
or consumed. The existing §18.1a terminal receiver is unchanged.
One selected both-Some branch may:
1. create the actual H_h.next=Some(ptr_t) while distinct O_h/O_t live;
2. within a head D_h-scoped reloan, call this producer with a real scoped
   head-link write ref plus original ptr_t, A_t and D_t; the producer itself
   performs head-link Some(ptr_t)->None;
3. receive and wholly destructure the returned LiveTail **after**
   the head ref/loan scope ends, optionally reloan using D_t, then call the
   existing terminal §18.1a receiver with the same original O_t/R_t/D_t;
4. separately end and deallocate O_h/R_h via A_h/D_h in caller main.
No other LiveTail producer/consumer source category is selected. This is
not a general owner interface.

### 18.1b.1 closed compiler-known nominal result and source spelling

After the single permitted §16.3 H declaration is fully completed, the compiler
may register **exactly one** H-specific, non-recursive, monomorphic,
fixed-three-field nominal `LiveTail` with:
~~~text
LiveTail {
    owned_ptr: ptr<H>,
    owned_allocation: Allocation,
    owned_domain: LifetimeDomain,
}
~~~
No source `struct LiveTail` declaration, generic `LiveTail<T>`, arbitrary
`Owner`, implicit constructor, destructor, owner trait, or user-chosen
representation/layout/ABI is implied. Just like the existing compiler-known
`OneBacking`, the name resolves to this one closed type in this profile;
a conflicting top-level ordinary declaration rejects. Derived `Copy` and
`Discardable` are both **false**, because the Allocation/Domain field values
are non-Copy and non-Discardable. `LiveTail` contains neither a live H
placement/occupancy root nor a `Storage`/slot claim.

Only the exact already selected §16.2
`LiveTail { owned_ptr: expr, owned_allocation: expr, owned_domain: expr }`
complete aggregate construction and §16.1
`let LiveTail { owned_ptr, owned_allocation, owned_domain } = expr;`
whole-value shorthand destructuring are exposed. Exactly all three fields
must be present once; field initializers evaluate left-to-right with ordinary
Copy/consume behavior and atomic complete value publication. No partial
aggregate move, field-by-field lifetime start, arbitrary field projection,
module privacy rule, pattern renaming or tuple/result syntax is selected.
The specific source constructor is admissible **only inside** the above
independently checked producer; the whole destructure is admissible only on
its known-return result in the selected both-Some caller. The nominal
field names are source spellings, not distinct authority categories.

### 18.1b.2 independent conditional producer definition check

Definition checker shall independently typecheck this producer using fresh,
*uncorrelated* symbolic formal parameter value packages. The only permitted
conditional input obligations for a LiveTail construction/return are
§18.1a's finite RequiredAtEntry(p,a,d) concerning the **existing** one current
complete O_t, same original full R_t and A_t, same governing D_t and d,
valid present ptr provenance/access, unique live typed occupancy, absent
simultaneous full raw claim, compatible loans/current dependencies and intact
eventual original full-R recovery after a **future** EndRoot. The producer
does **NOT** perform EndRoot or assume it has happened. Its input must have
sufficient future lifetime-ending/full-range recovery capability without
using or constructing raw Storage now.

A second, separately inferred, **finite head-link applicability** obligation
requires an independently valid scoped ref<write,Option<ptr<H>>> pointing to
the committed link field of a **different CURRENT H_h** on disjoint R_h and
governed D_h. At entry its current exact Option semantic value must be
Some(p) with the *same* provenance/current O_t identity as the tail ptr,
not just an address coincidence; caller evidence must show the ref's
read/write backing access and D_h-dependent loan scope, no conflicting
surviving link occurrence dependency, and correct relative field projection.
The head_link and p/a/d formals are uncorrelated in the independent
definition check. The receiver may assume these obligations **only
conditionally**, never from parameter static types or an imagined main.
The body performs exactly the existing replace(head_link,None) under
§17.4/§26.7, producing caller-visible Change/Reset without ending O_h/O_t.
The resulting LiveTail value must **not** depend on head_link or its
callee-local/head-D_h scoped capability. A body that cannot prove this
nonescape/result independence fails definition checking.

The definition checker may retain *unproved* finite relative O/R/D input
requirements exactly as §18.1a allows for its terminal body, and must
independently verify the body, complete constructor fields, left-to-right
Copy/consume, nonDiscardable exit compatibility, and result-nonescape.
No body assumption of a favorable actual caller, forged matched parameters,
host proof, or implicit `unchecked` is allowed. A no-caller invalid
definition rejects. A compiler incapable of retaining the correct symbolic
result relation must reject for precision, not infer it from three types.

On successful construction, the existing A_t and D_t authority **values**
move once from the producer parameters into one ordinary LiveTail value.
The Copy p token carries existing O_t provenance. The **compiler-internal
semantic correlation** carried by this value is:
~~~text
CarriesLiveH(live_tail, O_t, R_t, D_t):
    ptr field locates same CURRENT live O_t on existing R_t
    Allocation field contains exactly original A_t / R_t authority
    LifetimeDomain field contains exactly original D_t identity/authority
    O_t is typed-live with unique occupancy; no overlapping raw Storage
    no ending/free/reparenting/relocation of O_t or region is implied
~~~
This relation is **evidence**, not a new linear owner token, an assertion,
a duplicate Allocation, a backing region, a root or a warranty derived from
plain nominal static type. It is created only by compiler-proved constructor
applicability, not from field byte patterns or constructor spelling alone.
It must follow §13.5c / §18.5–18.8 hidden semantic value-package flow.

### 18.1b.3 every direct call, result, caller and terminal consumption

At **every actual known direct producer call** in the selected closed source,
after ordinary left-to-right argument evaluation, the compiler must prove all
the corresponding §18.1a RequiredAtEntry predicates from the actual
world-qualified CURRENT O/R/D/provenance/occupancy/loan/affine state. The
caller must **also** prove the above actual H_h link-ref/source/current
Some(p) correspondence, R_h disjoint from R_t, D_h-scoped ref liveness,
ordinary write permission, and the absence of surviving dependencies at
the replace. The producer, not a post-hoc C helper, changes the original
head link to None before returning the still-live tail obligation.
When the enclosing head loan scope expires, its result LiveTail cannot
depend on that head scope, and after the producer returns O_h/O_t remain
live; the caller later closes D_h only during independent head cleanup.
Wrong head ref, wrong current link payload, read-only scope or Unknown
value/provenance must reject even with a correctly matched tail triple. Mismatched
ptr/Allocation/Domain identities, Unknown or may-only proof, stale ptr/root,
live D_t-dependent ref or exclusive loan, consumed/duplicated authority,
no future full-R recovery proof, phantom None grants or numeric coincidental
IDs **must reject before backend**. No successful sibling call may stand in
for another call. The original donor A_t/D_t are then consumed by §18.2,
fresh producer formal bindings hold their original value-owned R_t/D_t
identities, and the separate heap O_t incarnation remains unchanged and live.

`return LiveTail {...};` applies §18.5/18.6 ordinary nonCopy consume-out
from the locally complete LiveTail value to the function result. The local
LiveTail *placement* incarnation ends; the returned value has a fresh result
placement, but the independent existing heap O_t placement, its R_t
backing and governing D_t relation do not move, end or become fresh.
The compiler's relative `CarriesLiveH` fact follows the result across
the known direct call to the fresh caller binding. It is not weakened to
type-only correlation or `Unknown`. If any live callee-local scoped ref or
current-value dependency would escape, §18.8 rejects.

The caller must wholly destructure the one nonCopy LiveTail result by
§16.1 exactly once. This consumes the package incarnation and transfers
the original A_t/D_t into fresh distinct field bindings while keeping
p's original Copy provenance. `CarriesLiveH` decomposes into the
corresponding *caller-evidenced* current O_t/R_t/D_t relations, not three
independently forged owners. Any subsequent actual §18.1a
`receive_and_release_tail(owned_ptr, owned_allocation, owned_domain)`
must **again** pass the existing every-call proof: same still-live O_t,
same full R_t, same D_t, no surviving scoped refs, no stale/unknown state.
That receiver's existing EndRoot → empty H slot → same full-R raw recovery →
D_t finalization → matched A_t deallocation remains unchanged; head cleanup
remains independent. The return/producer itself performs **zero frees**.
Its **one** head-link replace is a caller-visible post-state Change/Reset.
The caller's head loan must end before later D_h exclusive EndRoot; its
return result must survive that expiry without a head-scoped dependency.

First allocation `None`: no R_h/R_t, no producer/receiver, zero releases.
Second allocation `None`: only O_h/R_h/D_h exists and head's one
explicit matching release; no phantom LiveTail result. Both `Some`: two
distinct live O_h/O_t before detach, one LiveTail return with original
A_t/D_t and O_t still live, one later receiver tail release, one donor head
release. NonDiscardable normal-exit checks apply separately to all arms;
a result of a branch that has no tail must not be invented to unify them.
The preexisting pointer link `Some(ptr_t)->None` is a topology/product
observation: Copy link clearing alone is **not** producer authority and is
not a memory-safety precondition for packaging.

### 18.1b.4 full selected actual-source-shaped positive witness

The following is **proposed candidate source**, not admitted by canonical
Draft17.27 or executed by current P/F/native. It retains precisely two
syntactic `try_allocate_one<Node>` calls, solely in `main`.

~~~newlang
struct Node { next: Option<ptr<Node>>, payload: u8, }

fn detach_and_return_tail(
    head_link: ref<write, Option<ptr<Node>>>,
    p: ptr<Node>,
    a: Allocation,
    d: LifetimeDomain
) -> LiveTail {
    let old_link = replace(
        head_link, Option<ptr<Node>>::None);
    return LiveTail {
        owned_ptr: p,
        owned_allocation: a,
        owned_domain: d
    };
}

fn receive_and_release_tail(
    tail_ptr: ptr<Node>,
    tail_allocation: Allocation,
    tail_life: LifetimeDomain
) -> unit {
    loan_read(tail_life) { |stable_t|
        let tail_r = ref_from_ptr(read, tail_ptr, stable_t);
        unit
    };
    let empty_t = loan_exclusive_read(tail_life) { |ending_t|
        destroy(tail_ptr, ending_t)
    };
    let full_t = erase_slot<Node>(empty_t);
    finalize_domain(tail_life);
    deallocate(tail_allocation, full_t);
    unit
}

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(head_bundle) => {
            let OneBacking { allocation, raw } = head_bundle;
            let allocation_h = allocation;
            let vacant_h = into_slot<Node>(raw);
            let life_h = lifetime_domain();
            let ptr_h = loan_read(life_h) { |stable_h|
                initialize(vacant_h,
                    Node { next: Option<ptr<Node>>::None, payload: u8(1) },
                    stable_h)
            };

            match try_allocate_one<Node>() {
                None => {
                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
                Some(tail_bundle) => {
                    let OneBacking { allocation, raw } = tail_bundle;
                    let allocation_t = allocation;
                    let vacant_t = into_slot<Node>(raw);
                    let life_t = lifetime_domain();
                    let ptr_t = loan_read(life_t) { |stable_t|
                        initialize(vacant_t,
                            Node { next: Option<ptr<Node>>::None,
                                   payload: u8(2) },
                            stable_t)
                    };

                    let old_none = loan_read(life_h) { |stable_h|
                        let head_w = ref_from_ptr(write, ptr_h, stable_h);
                        replace(head_w@next,
                            Option<ptr<Node>>::Some(ptr_t))
                    };
                    let seen = loan_read(life_h) { |stable_h|
                        let head_r = ref_from_ptr(read, ptr_h, stable_h);
                        read(head_r@next)
                    };
                    match seen {
                        None => { unit },
                        Some(q) => {
                            loan_read(life_t) { |stable_t|
                                let tail_r = ref_from_ptr(read, q, stable_t);
                                unit
                            }
                        },
                    };
                    let LiveTail {
                        owned_ptr,
                        owned_allocation,
                        owned_domain
                    } = loan_read(life_h) { |stable_h|
                        let head_w2 = ref_from_ptr(write, ptr_h, stable_h);
                        detach_and_return_tail(
                            head_w2@next, ptr_t, allocation_t, life_t)
                    };

                    loan_read(owned_domain) { |stable_t|
                        let live_t = ref_from_ptr(read, owned_ptr, stable_t);
                        unit
                    };

                    receive_and_release_tail(
                        owned_ptr, owned_allocation, owned_domain);

                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
            }
        },
    }
}
~~~

**Syntactic caveat:** this example uses only already selected
`fn`, `return expr;`, consuming match, nominal complete construct/whole
destructure, one selected H declaration, `loan_read`, `loan_exclusive_read`
and `@` projection source spellings **except** for new compiler-known
`LiveTail` source/category/result/correlation selected *only by this
candidate*. The producer and second known call after return are new
closed source admissibility, NOT implementation precision within
Draft17.27. The example is an independent safe-source design criterion;
it is not an assertion that a current compiler accepts it.

### 18.1b.5 adversarial falsification and hard boundary

| Case | Mandatory disposition |
| --- | --- |
| correct p_t/A_t/D_t; return, reloan, receiver free once | eligible conditional positive; preserve O_t live across return |
| p_h/A_t/D_t | REJECT: p targets O_h governed D_h |
| p_t/A_h/D_t | REJECT: A_h backs R_h, not R_t |
| p_t/A_t/D_h | REJECT: D_h does not govern O_t |
| head-link ref is None, points to Some(ptr_h)/other root, or is read-only | REJECT: actual current Some(ptr_t) and write-capability proof missing |
| producer's returned LiveTail depends on caller head-loan scope | REJECT: §18.8 escape, not a transferable owner result |
| construct after destroy(O_t) | REJECT: no current live typed H root |
| construct while overlapping full raw Storage claimed | REJECT: occupancy conflict; cannot mint a second claim |
| live D_t-dependent ref/exclusive loan at transfer | REJECT: nonCopy domain transfer/dependency conflict |
| discard, duplicate or Copy LiveTail or drop A_t/D_t on return path | REJECT: nonCopy/nonDiscardable/normal-exit rules |
| return only ptr_t with A_t/D_t unconsumed | REJECT: no complete nonCopy owner result |
| attempt partial aggregate extraction without whole destructure | REJECT: §16.1 no ordinary partial move |
| same name/type but wrong actual R/D in another call site | REJECT: independent every-call proof |
| stale ptr_t after receiver EndRoot/free | token may remain; safe reloan REJECT |
| first/second None tries to produce borrowed tail owner | REJECT: missing root/authority; no phantom Some |
| post-return caller passes same A_t/D_t twice | REJECT second use after consume |
| Unknown / may-only / cross-world numeric-ID coincidence | REJECT or conservative precision reject, never silently admit |
| general `LiveTail<Other>`, 3rd H, forwarding producer, module/indirect entry | DEFERRED source, not a proved current unsafe program |

All negative categories are semantic obligations/expected compile-time
rejections, NOT claims of existing compiler diagnostic names or tests.
If compiler cannot preserve the O/R/D relation across temporary construction,
callee return, fresh caller binding and destructure, it must stop with
analysis-precision rejection before backend. No source reparse/host C
post-hoc proof can fill missing authority.

### 18.1b.6 no-foreclosure / separated downstream evidence

This one monomorphic LiveTail is a **bounded evidence-carrying *value*
envelope**, not a mandatory universal owning container type or source-visible
contract syntax. A future general aggregate/Vec/intrusive graph may hold
or transfer authorities differently; reference child vs owning child is
application policy, not inferred from `Option<ptr<H>>`.
No general ownership graph, separate compilation, indirect callback, ABI/FFI,
external/overlapping safe BackingRegion, general allocator, RAII, deep
recursive delete, concurrency, generic inferred owner/effect system, private
module, general tuple, return of raw Storage with live H, or relocation
is selected. Maintain §3 disjoint region nonalias, §14.5 D identity,
§18.6 placement-vs-value, §20.4 no hidden human proof.
Old `requires fn` / unchecked experimental hook is not silently made safe.

If separately authorized later, production must first prove independently
checked uncorrelated producer definition; every known producer call's exact
O/R/D/affine/loan conditions; single LiveTail nonCopy result value flow
and exact current head-link Some(ptr_t)->None from a D_h-scoped
mode-preserving write ref; single LiveTail nonCopy result value flow and
after-return current O_t and A_t/D_t identity; whole destructure and
existing §18.1a receiver positive/negative; 0/1/2 branch joins and
transactional failure. It must publish owned checked evidence or reject
with no C. A later *independently authorized* native oracle must show
original physical tail still live after actual producer return and
before separate receiver EndRoot/free, same real R_t pointer and matching
A_t handle, no implicit producer free, head unlink while tail live,
with **physical Some(ptr_t)->None head unlink performed inside
the source-lowered producer** (not donor source or C observer),
receiver tail real free then donor head free, exactly 0/1/2 matched frees
under first/second/both malloc outcomes, source-driven machine effects,
negative/observer corruption controls. Neither P/F/R nor cJSON/benchmark
PASS is authorized by this candidate itself.

## 18.1c Draft 17.29 — bounded two-H live-tail nonCopy custody after recipient return

**Canonical bounded source rule (Issue #214; accepted PR #215).** Reuse precisely §3.2/§16.3's
completed one-link `H` and **two and only two** syntactic nested fallible
`try_allocate_one<H>()` sites, with first-None / second-None / both-Some
disposal. Reuse Draft17.28 §18.1b's exact four-argument producer,
`LiveTail { owned_ptr:ptr<H>, owned_allocation:Allocation,
owned_domain:LifetimeDomain }`, head-link `Some(ptr_t)->None` inside its
own function, existing `CarriesLiveH` original O_t/R_t/D_t/A_t returned value
relation, and the exact existing §18.1a `unit` terminal receiver. Add **one**
new top-level named, monomorphic, non-generic, known-direct recipient
function, plus its exact caller-owned ordinary local custody, scoped
loan, extraction and final consumption source route. All source in one
semantic compilation unit. No new typed heap H root, BackingRegion, Storage,
new Allocation, lifetime domain, parent/child owning policy, hidden
destructor or source-visible dependent contract.

### 18.1c.1 Exact selected source categories; what is NOT already admitted

Current Draft17.28 §§16/17/18/26 provide the *core semantic basis*:
a nonCopy authority value may move through fresh value places without
moving the independently located heap H root (§14.5, §18.6); an ordinary
`ref<write,T>` may whole-`replace` its current semantic value and return
the previous value (§17.4); `Option<T>` is nonCopy/nonDiscardable when
`T=LiveTail` (§26.4); consuming `match` carries its active Some payload
as a value (§26.12); known direct calls preserve caller-visible
post-state (§13.5c/§18.7). None of these grants general actual-source
`LiveTail` storage/extraction under §18.1b's closed producer/receiver route.

This revision selects only the following additions inside the existing
both-Some branch, **after** the head-scoped producer's return:
- `let packet = loan_read(life_h) { |stable_h| ... exact existing
  detach_and_return_tail(head_w@next,ptr_t,A_t,D_t) }`, storing the
  full returned original `LiveTail` in a fresh caller binding **without**
  requiring immediate whole destructure;
- `let custody = Option<LiveTail>::None;`, one distinct caller-owned
  ordinary **local** sum place with its compiler-managed implicit local
  governing identity (§13.7), initially current None; exactly scoped
  `loan_write(custody) { |sink| ... }` yields one ordinary
  `ref<write,Option<LiveTail>>` (not exclusive or noalias);
- the exact independent known-direct
  `fn recipient_adopt(sink:ref<write,Option<LiveTail>>,
                      packet:LiveTail)->unit`
  with exactly its body in §18.1c.4. The function may not allocate,
  release, retain `sink`, borrow the B heap root, call unknown functions,
  return an owner/ref, or change any other place;
- `Option<LiveTail>::Some(packet)` whole construction consumes the one
  complete original packet; `replace(sink,Some(packet))` performs one
  lifetime-preserving entire sum update and transfers the old sum out;
  no partial occupancy or implicit owner cloning;
- later, after the first scoped loan and recipient call are over,
  exactly one new `loan_write(custody)` obtains the old
  `Option<LiveTail>` by
  `replace(slot,Option<LiveTail>::None)`; an exhaustive consuming match
  on this result transfers the original `LiveTail` Some payload into
  a fresh binding; existing exact `let LiveTail { owned_ptr,
  owned_allocation, owned_domain } = saved;` whole destructure now
  admits that **same proved original** payload, followed by the exact
  existing §18.1a terminal call in that Some arm;
- after the extraction, the caller consumes the now-proved-None local
  `custody` by the special *known-None consuming match* below.
  The original head H_h remains the donor's responsibility.

The above grants **no** general `Option<Owner<T>>`, mutable heap owner
field, user-visible generic `Owner`, other `LiveTail` constructor, function
result/relay, escaping `ref`, borrowed match owner extraction, or additional
`try_allocate_one<H>` site. No `ptr<H>` can mint or recover an
Allocation/Domain. The receiver's source proof is still required after
the later match; a sum's static type alone never proves current O/R/D.

### 18.1c.2 The critical nonDiscardable-None and exhaustiveness rule

**Non-copy/discard law unchanged:** `LiveTail` has `Copy=false` and
`Discardable=false`, hence `Option<LiveTail>` has both properties false
**regardless of its current variant** (§26.4). Therefore:
- `store(sink,Some(packet))` is NOT allowed: it attempts to discard the
  old statically nonDiscardable sum;
- `replace(sink,Some(packet));` as a discarded expression result is NOT
  allowed: its old `Option<LiveTail>` remains nonDiscardable even if
  entry was provably None;
- `Some(_)` wildcard or an implicitly dropped displaced Some authority
  is NOT allowed (§26.13);
- an ordinary one-arm `match x { None => ... }` remains NON-EXHAUSTIVE
  under §26.11 unless the following **two-site exact source exception**
  is mechanically proved.

**New extremely bounded source admissibility / proof-oriented elimination:**
Within this precise two-H profile only, allow
`match exact_option_value { None => { unit }, };` with the `Some` arm
*absent* in **exactly two** places:
1. `exact_option_value` is the **old-value result** of the recipient's
   sole `replace(sink, Option<LiveTail>::Some(packet))`. Its current
   variant MUST be proven to be None from a finite inferred
   `Current(Referent(sink))==None` at that caller, with no alias/current
   state invalidation before replace;
2. `exact_option_value` is the single caller-local `custody` after
   the one later `replace(custody,Option<LiveTail>::None)`, and after
   its new loan scope has ended. Its current variant MUST be proven
   None, with no intervening uncertain effect/alias/rebinding.

This is a narrowly delimited *statically unreachable-variant* match
coverage rule: the compiler must prove **by source semantic facts** that
the omitted Some arm is impossible in every actual execution of that
match. A type, programmer comment, address equality, runtime assertion,
optimistic may-set or human `CHECK` can NEVER supply this proof.
Definition-time known direct recipient checking may record the
`Current(sink)==None` predicate conditionally over a symbolic formal
ref, but EVERY actual caller must prove it independently before the
nonCopy packet is consumed. When this proof cannot be established,
compile-time rejection occurs BEFORE backend. It is not a general
refinement-type matcher, not a silent discard of an unexamined value,
not `unreachable`/panic/abort source, not automatic destruction, and
does not weaken normal §26.11 completeness elsewhere.

On a valid old-None match, the **entire** nonCopy
`Option<LiveTail>::None` *value* is consumed by §26.12, with **zero**
owner payloads to extract or discard. There is no hidden owner
destruction or authority generation. In the later exhaustive
old-Option match, `Some(saved)` transfers the complete carried owner
package and its original symbolic O_t/R_t/D_t/A_t identity into
`saved`; the empty `custody` local still requires the second
known-None match above. No use of `Some(_)` is allowed.

### 18.1c.3 Independent definition checker / exact call and state obligations

The recipient **definition** is checked with fresh, initially
UNCORRELATED symbolic `sink` referent and `packet` value, just as
§18.1a/b infer finite conditional requirements rather than assume a
favorable main. The only permitted conditional requirements are:
1. `packet` holds exactly ONE intact, current live H_t owner
   `CarriesLiveH(packet,O_t,R_t,D_t,A_t)` carried from the approved
   §18.1b producer, same current O_t incarnation on the original
   live/full R_t backing, original unique nonCopy Allocation A_t
   and D_t. This is **not** guaranteed by the static type `LiveTail`
   alone, a copied ptr or a fabricated constructor.
2. `sink` is a current valid ordinary scoped **write ref** to the
   *different caller-owned ordinary live local*
   `Option<LiveTail>` place C, with sufficient write permission and
   current **exact None**, with no surviving occurrence-dependent
   capability or conflicting ancestor/current-value dependency.
   Referent C is distinct from every parameter/result place and
   from R_t/R_h and is stable across this call (its caller implicit
   local governing identity, not a new user LifetimeDomain).
3. No hidden dependence of the packet on `sink`, its loan, donor
   head loan, recipient locals, or any expiring borrowed scope;
   actual `sink` aliases/overlap and intervening effects must be
   precisely substituted under §13.5c. Nonexclusive `ref<write>`
   does not prove noalias or prevent unrelated aliases by fiat.

At **each** actual known direct call the compiler must source-prove
all three requirement groups with world-qualified O/R/D/occurrence
identities; Missing/may/Unknown identities, stale O_t, consumed A_t/D_t,
already occupied C=Some(previous), a read-only or expired sink ref, or
live forbidden loan/ref dependency REJECT. No proof can be borrowed
from a favorable sibling call or from the all-Some branch as a whole.

Source-order: evaluating argument `sink` copies the scope-bound ordinary
ref, evaluating `packet` CONSUMES the original nonCopy caller binding.
Function-local `packet` then moves exactly once into the fresh complete
`Some(packet)` payload; `replace` changes ONLY caller's C sum current
semantic value from None to Some(original owner). The old None sum
returns as a nonCopy old-value result and is explicitly consumed by
the exact proven-None one-arm match. The recipient returns `unit`;
callee's nonCopy parameter is already Consumed; there is no residual
local authority and **no EndRoot/finalize/deallocate**. Caller-visible
post-state is `Current(C)=Some(original packet)` with a fresh conditional
Some payload occurrence P_C, updated Change/Reset/Value dependencies
but unchanged *C root incarnation* and unchanged independently placed
live **H_t root O_t/R_t/D_t** (§17.4/§26.7/§18.6). Owner package
semantic correlation is transferred into the new payload, not
reconstructed. The result/caller memory state MUST NOT depend on
callee local scope or the expired sink loan (§11/§18.8).

At the later caller read/write loan (the prior sink loan has ended),
`replace(C,None)` consumes the new value None into C, returns OLD
`Some(original packet)`, and ends P_C without ending original heap O_t.
Any live ref to P_C, or unproven alias effect that may have invalidated
the package relation, forbids safe continuation. An exhaustive by-value
match transfers the old Some payload's semantic package from the
returned old sum to fresh `saved:LiveTail` with original identity.
The terminal receiver again must independently prove
`RequiredAtEntry(owned_ptr,owned_allocation,owned_domain)` exactly on
current original O_t/R_t/D_t/A_t before performing the familiar
EndRoot→erase_slot/full Storage→finalize D_t→deallocate A_t.
After that, the C local is statically proved None and explicitly
consumed; donor independently releases O_h. No persistent borrowed
capability or stale owner remains.

### 18.1c.4 Exact canonical source-shaped witness, including both failure worlds

**Adopted source-shaped test contract, NOT yet fully admitted by the production
semantic checker or native-executed.** Lines introduced by this revision, including
`loan_write(custody)`, `Option<LiveTail>::Some` and the two
`match ... { None => ... }` forms, are **not** admitted by canonical
Draft17.28. Existing `struct Node`, `try_allocate_one`, head producer,
scoped H reloan, `replace` link and terminal receiver are quoted from
the existing accepted `tests/fixtures/live_tail_return.nl` source path
and retain exactly the same meaning. There are exactly two
syntactic allocation sites, not a third root.

~~~newlang
struct Node { next: Option<ptr<Node>>, payload: u8, }

fn detach_and_return_tail(
    head_link: ref<write, Option<ptr<Node>>>,
    p: ptr<Node>, a: Allocation, d: LifetimeDomain
) -> LiveTail {
    let old_link = replace(head_link, Option<ptr<Node>>::None);
    return LiveTail {
        owned_ptr: p,
        owned_allocation: a,
        owned_domain: d
    };
}

fn recipient_adopt(
    sink: ref<write, Option<LiveTail>>,
    packet: LiveTail
) -> unit {
    let displaced = replace(
        sink, Option<LiveTail>::Some(packet));
    match displaced {
        None => { unit },
    };
    unit
}

fn receive_and_release_tail(
    tail_ptr: ptr<Node>,
    tail_allocation: Allocation,
    tail_life: LifetimeDomain
) -> unit {
    loan_read(tail_life) { |stable_t|
        let tail_r = ref_from_ptr(read, tail_ptr, stable_t);
        unit
    };
    let empty_t = loan_exclusive_read(tail_life) { |ending_t|
        destroy(tail_ptr, ending_t)
    };
    let full_t = erase_slot<Node>(empty_t);
    finalize_domain(tail_life);
    deallocate(tail_allocation, full_t);
    unit
}

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(head_bundle) => {
            let OneBacking { allocation, raw } = head_bundle;
            let allocation_h = allocation;
            let vacant_h = into_slot<Node>(raw);
            let life_h = lifetime_domain();
            let ptr_h = loan_read(life_h) { |stable_h|
                initialize(vacant_h,
                    Node { next: Option<ptr<Node>>::None, payload: u8(1) },
                    stable_h)
            };

            match try_allocate_one<Node>() {
                None => {
                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
                Some(tail_bundle) => {
                    let OneBacking { allocation, raw } = tail_bundle;
                    let allocation_t = allocation;
                    let vacant_t = into_slot<Node>(raw);
                    let life_t = lifetime_domain();
                    let ptr_t = loan_read(life_t) { |stable_t|
                        initialize(vacant_t,
                            Node { next: Option<ptr<Node>>::None,
                                   payload: u8(2) },
                            stable_t)
                    };
                    let old_none = loan_read(life_h) { |stable_h|
                        let head_w = ref_from_ptr(write, ptr_h, stable_h);
                        replace(head_w@next,
                            Option<ptr<Node>>::Some(ptr_t))
                    };
                    let packet = loan_read(life_h) { |stable_h|
                        let head_w2 = ref_from_ptr(write, ptr_h, stable_h);
                        detach_and_return_tail(
                            head_w2@next, ptr_t, allocation_t, life_t)
                    };

                    // Head loan has ended; tail remains O_t on R_t under D_t.
                    // Only THIS caller-owned ordinary local stores A_t/D_t.
                    let custody = Option<LiveTail>::None;

                    // Positive preflight value: None => adopt; replace the
                    // initializer by Some(ptr_h) to exercise REFUSAL before
                    // the nonCopy packet argument is consumed.
                    let admit_flag = Option<ptr<Node>>::None;
                    match admit_flag {
                        None => {
                            loan_write(custody) { |sink|
                                recipient_adopt(sink, packet)
                            };
                            unit
                        },
                        Some(reason) => {
                            // Must release the still-caller-owned packet.
                            let LiveTail {
                                owned_ptr, owned_allocation, owned_domain
                            } = packet;
                            receive_and_release_tail(
                                owned_ptr, owned_allocation, owned_domain);
                            unit
                        },
                    };

                    // The previous sink scope and recipient frame are gone.
                    // This obtains either original Some(packet) (admitted)
                    // or None (refused). Both have explicit consuming arms.
                    let recovered = loan_write(custody) { |sink|
                        replace(sink, Option<LiveTail>::None)
                    };
                    match recovered {
                        None => { unit },
                        Some(saved) => {
                            let LiveTail {
                                owned_ptr, owned_allocation, owned_domain
                            } = saved;
                            receive_and_release_tail(
                                owned_ptr, owned_allocation, owned_domain);
                            unit
                        },
                    };

                    // custody itself is still nonDiscardable at None.
                    // Proof of exact current None is required, NOT a drop.
                    match custody {
                        None => { unit },
                    };

                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
            }
        },
    }
}
~~~

`admit_flag` is a Copy policy example, not a safety proof or new
language feature; positive value None calls the recipient. The explicitly
specified alternative `Some(ptr_h)` exercises pre-consume refusal
without consuming `packet` into recipient or fabricating a third root.
No `Some` payload automatically owns the node indicated by its Copy
ptr; the packet's original A_t/D_t are the only deallocation rights.

### 18.1c.5 Exact outcomes, failure / rollback / negative test contract

| Runtime branch | Original allocations and owners | Actual legal normal-exit result |
| --- | --- | --- |
| first `None` | no R_h/R_t, no packet, no custody | 0 frees, no recipient or terminal receiver |
| head `Some`, second `None` | only original R_h/A_h/D_h | head EndRoot/full R_h/finalize/deallocate ONCE |
| both `Some`, recipient accepts | distinct R_h/R_t live; produced packet originally A_t/D_t | donor packet consumed at call; recipient installs original packet in caller C and returns unit with zero frees; caller later extracts, terminal frees original tail ONCE, then donor head ONCE (2 frees) |
| both `Some`, **pre-consume refusal** | same original two roots, packet remains caller-owned | explicit terminal tail free in refusal arm; C remains None; old C extraction yields None; head independently freed (2 frees), no owner duplication |
| sink originally `Some(previous)` or state Unknown | potentially additional nonCopy responsibility | REJECT the recipient call before value consumption/effects; do not silently replace and lose prior owner |
| runtime-failing / post-consume refusal | packet already transferred | NOT ADMITTED: a `bool` return dropping owner is forbidden; a different explicit return/reinstallation protocol would require new authorization |

All actual primitive writes for this slice are *total source-level semantic
transitions* once their preconditions are proven. No third runtime
allocation/exception/partial initialization is added by sum storage:
`Option<LiveTail>` is an ordinary caller local; the whole sum
`None->Some(packet)` update and later `Some->None` update are each single
semantic transitions (§17.4/§26.7), not a promise of CPU atomic
cross-thread publication. Runtime allocation failure exists only at
the two existing `try_allocate_one<H>()` sites, each handled. Compiler
analysis/emitter resource/OOM failure must leave no accepted partially
checked artifact; that is a later production verification condition.
There is NO automatic rollback after ownership consume, no hidden
destructor, no C observer repairing a state, and no destructor-like
handling of an unreachable `Some` branch.

**Adversarial required compile-time cases:**
1. `packet` has wrong O_t ptr / A_h / D_h or nonmatching world-qualified
   backing: reject; `LiveTail` static type/copy pointer insufficient.
2. donor reuses `allocation_t`/`life_t` or `packet` after producer or
   recipient consume: reject; no double owner/terminal free.
3. sink's current value `Some(prior)` (even if static type same) or
   may-be-Some: reject *every actual* recipient call, cannot discard prior.
4. `store(sink,Some(packet))`, or `replace` old result dropped: reject
   because `Option<LiveTail>` nonDiscardable even at None.
5. omitted Some arm in any other match, or the bounded None-only match
   without source-proven exact None: reject under §26.11.
6. `Some(_)` wildcard when the payload is nonDiscardable LiveTail:
   reject under §26.13.
7. an ordinary write-ref still live from a conflicting/overlapping
   place, an old payload-dependent ref surviving `Some->None`, or a
   stale loan escaping call/return: reject on §13/§18.8.
8. read-only sink ref used for `replace` or ptr token made into ref
   without same D/provenance: reject; write never amplifies.
9. recipient returns unit while leaving nonCopy `packet` Available,
   or installs only `owned_ptr` without A_t/D_t: reject on
   §18.3 / absence of complete nonCopy transfer.
10. after extraction reuse stale Some payload ref or phantom sum
    provenance, or terminal free using wrong A/D: reject.
11. `sink` in caller and another ref aliasing its same sum place with
    unmodeled mutation before call: reject or conservatively
    precision-reject if `Current(sink)==None` is Unknown. Ordinary
    write-ref is NOT noalias; transitive source effects count.
12. first/second allocation None falsely constructing packet/sink
    owner, or branch availability mismatch: reject (§27.3).
13. application policy choosing refusal or storing an unrelated Copy
    ptr in H_h.next without minting wrong release authority is not
    automatically a language memory-safety violation; distinguish
    product oracle from semantic rejection.

**Future implementation tests, NOT RUN OR AUTHORIZED NOW:**
definition checker with completely uncorrelated symbolic `sink`
and `packet`, conditional source-proven exact vacant state and original
carrier correspondence, all actual caller checks, both None-only
consuming sites, duplicate/alias/Unknown corruption controls,
transactional checker/artifact OOM rejection, source renaming
metamorphism; optionally later independently authorized native C17
observer confirms *same original* tail allocation/root/domain
through producer → recipient caller-local Some → recipient return →
later old-value move → receiver free, no frees inside producer or
recipient, original head cleanup and 0/1/2 world counts. Do not infer from this adopted source contract that the production compiler
already admits its entire source, or that native execution, a complete
source-to-model proof, independent R validation or cJSON PASS has occurred.
A separate bounded finite FormalProof model does not establish production
source-checker or native correctness.

### 18.1c.6 Gate §4.2 / compatibility and no foreclosure

- **KEEP** (§3.1–3.4, §10–14, §14.5, §17.4, §18.6):
  original O_t/R_t/D_t/A_t conserved, `ref<write>` nonexclusive,
  no borrowed ref escaping, no authority from Copy ptr or Option
  static type, no simultaneous full raw while occupied.
- **KEEP** (§16.1/16.2/§26.4/26.7/26.12/§27):
  whole-aggregate nonCopy move, nonDiscardable statically,
  entire sum updates with fresh Some occurrence, ordinary
  consuming match with payload moved, sound branch join.
- **INTENTIONALLY EXTEND** only one 2-H same-H known-direct recipient
  and caller-owned ordinary `Option<LiveTail>` slot source,
  strict independently inferred/current None per-call proof and
  exactly two statically known-None one-arm consuming match sites.
  Those two exceptions are **new source admissibility**, not a
  general relaxation of §26.11 or hidden conditional Drop.
  §18.1b existing terminal receiver remains same operation.
- **DEFER** general owner-container APIs, arbitrary aggregate fields,
  heap custody, non-None replacement policies, receiver failure after
  consume, user-written proof/contracts, traits/effects, RAII,
  foreign ABI/layout/FFI, extra roots, three-link nodes, nested
  C graph ownership, callbacks/indirect calls, concurrency,
  separate compilation, generic inference beyond this one H.
- **No foreclosure:** a `LiveTail` in a *caller ordinary local* does
  NOT imply that a physical cJSON parent owns its child on ptr
  assignment. Future real containers may implement explicit
  custodial policy without changing the core `ptr` semantics;
  the source exact match exception is **not** a general
  instance-based `Discardable` trait nor a forced universal owner
  envelope. Keep physical memory/ABI and runtime owner tables
  outside the language claim.

**Historical evidence:** DI-001/006/007/008/009/010/011/012
and experimental Surface Draft1/1.1 ordinary nonCopy functions and
whole aggregate / sum construction, optional experimental owner
bridges; older M0 receiver/module/private source experimental only
(no Allocation/LifetimeDomain/destroy). Earlier normative Draft17.26
two allocation sites, Draft17.27 §18.1a terminal known call,
Draft17.28 §18.1b only original live-tail return already adopted.
Issue #213 five-root feasibility is product pressure, not
authorization. The complete older M9 conversation is not assumed
exhaustively audited.

**Draft17.48 signpost.** When independently reviewed protected main selects Draft17.48, the bounded additions and clarifications in §18.1d apply to the stated §§18.1b–c and §3.2 source positions. Earlier source limits and historical decisions remain in force outside those exceptions; the original closed forms are not withdrawn.

## 18.1d Draft17.48 — bounded ordinary non-Copy whole-value transport in the selected two-H unit

**Status and precedence.** PROPOSED (unmerged) until independent review, protected-main adoption and explicit CURRENT_SPEC selection of Draft17.48. On selection, this subsection is an additive exception to the earlier closed source/use-context fences of §§3.2, 18.1b and 18.1c for the precise positions below. It does not extend §16.4's structurally Copy ordinary product source to authority-bearing products, or open arbitrary non-Copy function signatures. Existing complete selected source alternatives remain valid. The underlying value-use, source-order, scope, normal-exit, authority and target rules are unchanged. These bounded source choices do not define the implementation algorithm or prescribe a separate transport rule for each carrier.

### Existing carriers and applicable unit

Use the same selected one-link H, the two static nested fallible allocation sites and the independently checked producer, terminal and (where present) custody recipient of §§3.2 and 18.1a–c. Preserve both allocation failure arms, original head/tail topology operations and their existing applicability, and the complete matching releases. Only the already registered concrete, non-Copy/non-Discardable nominal packages LiveTail (the complete live-tail ptr/Allocation/Domain relation under §18.1b) and OneBacking (the original matching Allocation and full raw Storage of §3.2, before typed initialization of that allocation) are eligible for the additional transparent transport. Their nominal identities and complete field identities remain distinct. Neither type's spelling or static type confers a proof of its current authority.

### Producer normal completion (T09a)

Keep the existing independently checked four-argument producer, with the same one authentic head-link replacement and actual complete LiveTail constructor under §18.1b.1–3. Its normal result may be the complete constructor as the body tail expression, or the existing explicit `return LiveTail {...};`. It may instead bind that complete constructor once to a fresh ordinary local and use that actual local as the body tail expression or as `return local;`. All forms have the exact LiveTail result type, the same actual constructor inputs, one head Change/Reset and zero frees. The constructor tail has no semicolon; the explicit Return is the terminating item of §27.9. In the local form the local's ordinary non-Copy value-use consumes the actual local at the function result. No extra producer behavior, early alternative exit, result type, additional owner constructor or forwarding from unmatched parameters is selected by this clause. The earlier explicit Return and ordinary selected aliases, result placement and optional same-D caller read remain valid; they are not special backend profiles.

For example, after the actual existing replace, either of the following endings uses the same original fields:
~~~newlang
LiveTail { owned_ptr: p, owned_allocation: a, owned_domain: d }
~~~
~~~newlang
let produced = LiveTail { owned_ptr: p, owned_allocation: a, owned_domain: d };
return produced;
~~~
Replacing the latter Return by the tail expression `produced` is the corresponding normal-completion form. Ordinary declaration, type, field, lookup and freshness rules apply to all these forms.

### Lexical transport of the returned packet (T08)

In the selected both-Some donor, after the actual producer's result has been received into the fresh local packet and the entire head-loan scope has closed, and before the existing custody policy/recipient/pre-consume refusal or the existing retained policy/terminal continuation, admit one or two consecutive fresh simple local whole rebindings by ordinary `let destination = source;`. The first source is the actual returned packet; a second source is its immediate fresh receiver. For example:
~~~newlang
let moved = packet;
let final_packet = moved;
~~~
Use the last receiver (or moved in the one-hop case) in place of the original packet at its existing complete consumption sites, including both policy arms where applicable. This does not add a new consumer or change the policy/custody logic. No borrow, ref escape, whole reconstruction, new owner, hidden cleanup or new control-flow construct occurs. Each earlier binding is Consumed; the final packet is still the same original full owner package. Names, static counts used in later tests, and field order are not transfer semantics. Additional local rebindings outside this context remain separate source selections. The old zero-hop route remains valid.

### Transparent ordinary by-value relay (T09b and T11)

Allow one additional top-level ordinary non-generic known direct function in an otherwise selected unit, with exactly one by-value parameter and an explicit result of that same resolved nominal type: either LiveTail or OneBacking. No new generic function, overload, receiver, associated lookup or type registration is selected. Its straight-line body returns the actual formal by ordinary value-use, either as the body tail expression or the explicit Return item, or transfers it once into a fresh simple local and uses that actual local in one of those two result forms. It has no other operation: no projection, destructure, reconstruction, ref/loan acquisition, call, branch, external effect, allocation, initialization, EndRoot, release, custody mutation, failure or additional owner. Independently check the definition using a fresh symbolic formal package, without manufacturing any constituent identity or assuming an actual caller. The result is the identical incoming complete semantic package transported by ordinary consume-out and exit rules. Example bodies (in separate source units):
~~~newlang
fn relay(packet: LiveTail) -> LiveTail {
    let moved = packet;
    moved
}
~~~
~~~newlang
fn relay(bundle: OneBacking) -> OneBacking {
    let moved = bundle;
    return moved;
}
~~~
An otherwise identical body with the other termination form is eligible. An ordinary parameter or local binding is not a privileged spelling; ordinary lookup and exact signature/type checks determine the call. All actual argument evaluation and result handling are ordinary value-use, not implicit borrow. An invalid ordinary call has no fallback to a builtin producer or terminal.

For a LiveTail relay, in the same both-Some scope and position as the lexical transport above (after the head loan closes, before any selected policy/recipient/terminal use), admit one or two sequential calls of the same independently checked relay using the actual packet and then, for a second call, its fresh actual returned binding. Receive each result in a fresh ordinary local of that exact type. For example:
~~~newlang
let moved = relay(packet);
let final_packet = relay(moved);
~~~
Use the last actual packet in the existing custody/retained/terminal continuation. A one-call variant is obtained by omitting the second line and using moved. Do not substitute a cached ptr, an earlier Consumed local or a reconstructed package for the actual result. The lexical transport and relay alternatives are separate newly selected transport sites; this subsection does not require or select concatenation of their additional chains.

For a OneBacking relay, at either one of the existing allocation sites' actual successful Some arm entries, and before that actual original OneBacking is wholly destructured, admit one or two consecutive direct calls of the same OneBacking relay and fresh result bindings. Then wholly destructure the final returned bundle instead of the original Some binder, under the existing complete pattern with allocation and raw fields. For example, at the head success arm:
~~~newlang
let moved = relay(head_bundle);
let OneBacking { allocation, raw } = moved;
~~~
or insert `let final_bundle = relay(moved);` and destructure that final binding instead. The tail-success alternative acts on its own actual bundle, not the head's. The success arm's original Allocation and full raw Storage are preserved, without any typed root for that allocation having been started yet. Do not add a new allocation site, a raw-only shortcut, a helper call on a None or a second chosen allocation site in that unit. Existing slot/domain/initialize and eventual EndRoot/full raw recovery/finalize/deallocate sequence follows unchanged. With the head-success relay, the subsequent second allocation may fail: the head's complete original responsibility is still discharged exactly once; the relay does not require the second allocation to succeed.

Select at most one of the added lexical or relay transport alternatives in a unit. The two carriers' relay witnesses use separate units. Producer ending and the existing custody/retained/fork alternatives are compatible with these selected positions; no arbitrary combinations, general relay graph, recursion, indirect call, arbitrary non-Copy type or user-defined non-Copy product is selected. The one/two-hop limit is a bounded source eligibility decision, not a semantic hop limit or an implementation whitelist.

### Same-packet terminal fork (T12) and retained policy

Confirm the existing exact packet fork sibling of the selected two-H producer/terminal route. After head-loan closure and receipt of the actual packet (or the final receiver of the transport selected above), an ordinary exhaustive by-value MATCH on the existing Copy `Option<ptr<H>>` policy value has two ordinary normal unit arms. Each arm wholly destructures that same incoming available packet once and invokes the existing exact terminal receiver on its own three actual received fields. Both arms discharge the same original tail responsibility; no arm yields a non-Copy result, manufactures a different owner, changes custody, or selects a different lifecycle. Example policy and continuation, using the actual packet:
~~~newlang
let policy = Option<ptr<Node>>::None;
match policy {
    None => {
        let LiveTail { owned_ptr, owned_allocation, owned_domain } = packet;
        receive_and_release_tail(owned_ptr, owned_allocation, owned_domain);
        unit
    },
    Some(q) => {
        let LiveTail { owned_ptr, owned_allocation, owned_domain } = packet;
        receive_and_release_tail(owned_ptr, owned_allocation, owned_domain);
        unit
    },
};
~~~
The existing separate Some(ptr_h) policy witness, ordinary alpha-renaming, reversed arm order and one actual Copy ptr alias for the terminal argument preserve the same contract; the policy payload is not tail ownership evidence. Both arms are checked independently even if one is not executed by a given literal policy. Only the actual selected arm consumes the incoming packet at runtime. Their normal join has the packet Consumed and the tail ended/released in both worlds; the original head remains available for its independent cleanup. A normal arm retaining the packet and another consuming it cannot be accepted as this fork. The earlier retained sibling instead has both policy arms preserve the same packet and the single complete consumption after the normal join. Do not conflate these two contracts. The custody accept/refuse and extraction paths retain their existing precise availability, occurrence, current-value and two known-None obligations under §18.1c.

No general non-Copy IF/MATCH result join of different packages, new Return-in-arm shape, new Result/failure value, dynamic policy contract or post-consume owner refund is selected. Those are separate route 3/4 source and proof decisions. The exact same-packet fork is an eligible route 2 terminal-use contrast, not completion of those other routes.

### Common transfer and exit obligations (all selected forms)

For every ordinary non-Copy value-use into a destination, apply §§4.7, 7, 13.5a–c, 14.5, 16.1 and 18.2–8. The source binding is Consumed and its ordinary source value-place incarnation ends, while the destination starts its fresh placement/incarnation and governing relation. For temporaries/function results require the actual source/destination identities and lifetime transitions; do not require the same named-binding ID representation for every temporary. The complete incoming semantic package, including value-owned Allocation, Domain identity, Storage claim/backing/range where present, ptr provenance and dependencies, is transferred exactly once. The independent original heap O_t/R_t and its governing D_t relation and occupancy are not moved, ended or minted by this transfer. The source object's own placement relation is not a constituent transferred with the value; an old ptr to that source place is not retargeted. Ordinary exclusive-ref reborrow and lifetime-preserving replace remain different operations. The actual former binding cannot be used again. Any live capability/dependency conflicting with its ending place, domain-value transfer or ending scope must reject. No dependency is removed merely by the call, new placement or result.

Independently check every relay definition and every actual call (including all applicable branches and repeated calls), using symbolic packages and relative entry requirements for the already selected operation only. For a transparent relay the body does not establish CarriesLiveH or a full raw claim from its type, nor add a lifecycle precondition that its body does not perform. At its actual selected site require the intact current existing source-issued package and ordinary transfer/exit compatibility, preserve all its genuine correlations and actual caller state by substitution, and require the existing producer/recipient/terminal/slot operations' own independent applicability proof at each actual use. A LifeTail-like type name, a numeric ID/address, a different call or another world, or a may-only/Unknown relation does not discharge an actual obligation. For OneBacking authenticate the existing matched Allocation and full raw range in the success world; for LiveTail preserve its existing live-root relation. A callee ending scope may not survive in the returned package or caller memory. The direct relay neither allocates nor frees and has no other caller-visible change except ordinary actual/formal/result responsibility transfer. Require exact source-order evaluation and each actual argument/result mapping; no detached reconstruction from expected output values.

Normal tail completion and explicit Return have the same §18.3/18.8 normal-exit responsibility and dependency obligations; Return is a terminator and does not join as a normal block result. All reachable normal exits have every nonDiscardable responsibility consumed, explicitly transferred to a live receiver or returned as the actual complete result; no hidden discard. The producer, relay and recipient each free zero; a terminal receiver and the independent donor cleanup perform the existing matching EndRoot, full raw recovery, Domain finalize and Allocation deallocate exactly once for each actual live original they own. For the pre-slot OneBacking transport no H exists for that claim until the existing initialize. First allocation failure has zero user-owned originals/frees, second failure one matching head release, both successes exactly one original tail and one original head release. The legal pre-consume policy refusal in §18.1c chooses the explicit cleanup before evaluating the recipient's non-Copy actual. It is not a failed ordinary call or an automatic rollback after consumption. No post-consume bool/unit failure/refund, exception or implicit cleanup; static applicability failure, runtime allocation None, legal policy refusal and compiler-resource failure are distinct.

### Validation, no foreclosure and independent review

Verify the actual source-to-checked/owned package flow, exact type and actual source/destination transitions and worlds, current original backing/occupancy/authority and applicable exit/post-state relations. Transport itself shall be reusable across the eligible carriers without a semantic rule keyed to the name LiveTail, field count, source shape count, number of hops or a physical byte copy; typed field identities and layout and selected operation applicability remain necessary. Preserve the previous source validation, corruption/rollback/no-clobber conditions and the true negative controls: use-after-consume, partial extraction, lost/duplicate obligations, stale origin, wrong A/D/backing, invalid current sink, dependency escape and forged cross-world relations reject at their actual layer. The physical C mapping under §23 must retain actual values and original lifecycle operations; a valid optimization may omit a physical copy, not a semantic transfer or required release. Distinguish true semantic/owned rejection, unselected source, and selected-but-unsupported backend. Later native observations verify actual value/state/exit and per-original 0/1/2 releases with no observer repairing the source. Historical emitted bytes or historical unsupported diagnostic are not language oracles. No exact runtime address equates ghost identity. Freeze source variants/oracles separately by C before P/R; no general proof or implementation result is claimed by this candidate.

KEEP earlier bounded source/authority rules in DI-009–013, DI-008 whole consumption, DI-001/006/007 syntax and loan decisions and DI-032 structurally Copy source; extend only the stated transport/normal-completion and same-packet terminal-use positions. General user-defined non-Copy product, generic/associated/indirect/recursive relay, more source forms and allocations, caller ownership/refund API, ABI/FFI, general IF/Return/MATCH/Result and new trusted issuer are DEFERRED. If actual source or evidence requires new authority, incompatible rules or missing transfer/exit proof, HOLD for C, not a source-specific bypass or retroactive change of the frozen denominator. Product GO #624 PAUSED / H1 and #2116 HOLD.


## 18.1e Draft17.49 — bounded ordinary non-Copy IF results and Return

On reviewed protected-main CURRENT_SPEC selection of this Draft, this subsection adds a source alternative to §§3.2 and 18.1b–d. Use the existing completed one-link H and exactly the two statically nested `try_allocate_one<H>()` sites of §3.2. In this alternative, a successful OneBacking may remain whole through the second allocation attempt and through the selection, before starting any typed occupancy for its BackingRegion. Each reachable Some contributes only its actual original, unique Allocation and matching full-range raw Storage. A first None contributes no original, and a second None leaves the actual first original with its live full raw claim for explicit cleanup. Both success grants are distinct and disjoint under §3.2.

An ordinary lexical IF in the successful selection, or in an independently checked ordinary non-generic known-direct helper for it, may transfer a whole current OneBacking to its normal result or to the enclosing function's actual result. A helper may take the actual whole grants by value and return one original grant by value. Its other inputs are eligible Copy data for selection. Its caller-visible effects in this alternative are transfer of the selected original and matching explicit pre-slot release of the other original. Check the definition with symbolic formal packages and relative obligations, then prove the actual input, distinctness, authority, effects and result relation at every call. The helper must return the actual selected original. Qualification follows the issued package and checked edge/binding/result; names, counts of forwarding steps, physical equality and the shapes of downstream consumers carry no evidence. Ordinary whole rebindings that preserve these obligations may connect the issuances, control edges and receivers within this source alternative.

Evaluate the condition once and execute only the chosen arm. On a reachable normal arm, the tail transfers its actual available package into a fresh IF result placement using §§18.6 and 27.4. An explicit `return expression;` in a §19.1 return-enabled context transfers its actual result to the enclosing function exit under §§18.5–8 and 27.9. It skips subsequent execution and contributes no normal result, availability, dependency or memory state to any exited lexical construct. One normal edge alone determines the normal continuation. With zero normal edges there is no normal result or post-state. Tail completion and Return each enforce all function-exit obligations. Return eligibility stops at the existing loan and nonescaping callable boundaries.

For every statically reachable edge, end the source value-place incarnation and start the actual destination placement for each non-Copy transfer. Preserve the exact whole dynamic package, including its value-owned authority, backing, range, provenance and dependencies where applicable. The independent carried backing or heap incarnation and governing relation persist through the transfer. Require exact outer non-Copy availability agreement across normal edges. The visible result, package, dependencies, and current memory and lifecycle state must stay correlated to the same incoming edge, also when the helper maps a function exit to its caller result and post-state. A subsequent operation must establish its preconditions in every reaching world with the corresponding actual original. Same static type, address, a fact from a different edge, or an unresolved approximation cannot establish an authority obligation. Apply the ordinary ending-scope, loan, and caller-state checks to every surviving result and state.

In each successful selection exit one original continues as the whole result. Explicitly consume the other original exactly once by whole-destructuring it and calling the existing `deallocate(allocation, raw)`. This pre-slot source position is eligible only for that actual original Allocation and full raw Storage of the same live BackingRegion, with no slot, typed root, overlapping claim or conflicting dependency and with all other §3.2 conditions. The second-None arm uses the same rule on its lone original. At the receiver of the actual selected result, the whole-destructured package may enter the existing §3.2 `into_slot<H>` and typed initialization, committed H use under the matching scoped loan, and explicit matching EndRoot, erase, Domain finalize and deallocate sequence. A receiver may instead perform the same proved pre-slot raw release. The enclosing allocation execution discharges zero, one, or both original regions exactly once according to its actual failure or success world. All surviving current authority and memory must satisfy ordinary scope and exit checks. Reject lost, duplicated, partially extracted, already consumed, stale, cross-origin, cross-edge, mismatched, or escaping responsibilities.

As a same-original control within the existing §18.1b/§18.1d LiveTail retained terminal route, after the actual producer result is received and the head loan closes, an ordinary IF may yield that same whole incoming LiveTail on each normal edge, with any intervening whole transfers satisfying the rules above. The actual IF result goes to the existing whole destructure and independently checked terminal receiver. The original live tail's O/R/A/D, separate original head release, and nonescape, scope and applicability conditions apply. This exception selects one original LiveTail throughout the IF; selection between different LiveTail originals and new LiveTail helper signatures remain deferred.

This selection uses ordinary IF and Return in a finite acyclic ownership flow. General MATCH/loop joins, new carrier construction or issuers, general allocation surfaces, owner/refund APIs and dependent ABI/visibility decisions remain deferred. Implementation representation and the number of ordinary moves are independent of source eligibility.

## 18.2 argument passing

argument expression は source order で評価し、通常の value-use 規則を適用する。

existing Copy binding を argument に使うと copy。
existing non-Copy binding を argument に使うと consume / ownership transfer。

ただし、already-selected parameterまたはprimitive operandがcompatibleな`exclusive ref<...,T>`を要求し、
actualがexisting exclusive-ref bindingである場合は例外とする。
このargument useは§12.1のexclusive reborrowであり、parent exclusive-ref bindingのownership transferではない。

child exclusive refのscopeはcall / operation extent以下であり、
childがliveな間だけparentのconflicting useをsuspendする。
child終了後、parent bindingは再びusableになる。

この例外はexclusive-ref argument useだけに適用する。
ordinary `T` からのimplicit borrowや、他のnon-Copy / affine authority value一般へのreborrowを導入しない。

```text
f(x)
```

だけでよく、explicit `move` keyword は存在しない。

ordinary transferの場合、callee parameter は transfer された値を持つ fresh binding になる。

§12.1のexclusive reborrowの場合、callee parameterはcaller parentから派生した
fresh child exclusive capability bindingであり、caller parentのownershipを受け取るわけではない。

argument valueがhidden scope / semantic dependencyを持つ場合、
callee parameter bindingはそのdependencyを受け継ぐ。
function callはdependency laundering boundaryではない。

## 18.3 parameter lifetime

parameter は callee local binding である。

non-Discardable non-Copy parameter は、すべての normal function exit path で Available のまま残ってはならない。

## 18.4 no implicit borrow

ordinary function boundary は暗黙 borrow を行わない。

parameter が `ref<read,T>` を要求するなら caller はその ref / loaned capability を明示的に用意する。

§12.1のexclusive reborrowはこのruleの例外ではない。
actual argumentは既にexclusive-ref capabilityであり、ordinary valueからrefを暗黙生成していない。

value-use が non-Copy を自動 consume することと、implicit borrow は別概念である。

## 18.5 function result

function body は exactly-once lexical block である。

normal completion した場合、body の末尾 expression が function result になる。

result valueがhidden dependencyを持つ場合、
通常のvalue flowとしてresult側へdependencyを伝播する。
ただしordinary `ref`等のscope-bound capabilityは既存のnon-escape ruleを満たさなければならない。

```text
fn identity<T>(x: T) -> T {
    x
}
```

generic `T` は non-Copy として扱われるため、末尾 `x` の value-use が parameter binding を consume して result へ transfer する。

early exit が必要な場合、§19.1のexact lexical-block sourceでは:

```text
return expr;
```

を control-flow terminator item として使用できる。

semantic にいう `return expr` はこのterminatorを指し、sourceではsemicolonを含む上記formを用いる。
`expr` にも通常の value-use 規則を適用する。
`return` 自体は ordinary expressionではなく、normal block resultを持たない。

scope-bound ref / capability は、その scope dependency を満たさない形で function から return できない。
v0 の ordinary `ref` は原則として return 不可。

`ptr<T>` や transferable owner / authority は return できる。

## 18.6 value transfer / consume-out と pointer

non-Copy valueをexisting source placeからordinary value destinationへtransferする場合、
source placeからvalueを **consume-out** する。

```text
let y = x
f(x)
return x
```

等が該当する。

sourceがordinary lifetime rootなら:

- source object incarnationは終了
- source placement backing relationとsource governing-domain relationは終了し、semantic value packageへtransferされない
- source current semantic value packageはdestinationへtransfer
- destinationには別object incarnationが開始
- destination placement backing relationはdestination local/storageからfreshに決まる
- destination governing-domain relationはdestination lifetime-start側のexplicit/implicit domainからfreshに決まる
- source側に残るvacant/raw Storage responsibilityはcompiler-managed localなら内部処理してよい

value内部がcarryする`Storage` / `Allocation` / ptr provenance / backing dependency等は
semantic value packageの一部として通常どおりtransferする。
source object自身のplacement relationとは別物である。

既存 `ptr` はdestination objectへretargetしない。

これはlifetime-preserving `replace` と異なる。

```text
ordinary consume-out:
    source incarnation ends

replace:
    destination incarnation remains
    destination current value changes
```

ABI / optimizerはphysical copyを省略してよいが、
source semantics上のincarnation distinctionを壊してはならない。

address-sensitive value内部のself/interior ptrを自動修復しない。

## 18.7 caller-visible current-value state

function callはcaller-visible memoryのhidden dependency stateをlaunderしない。

calleeが`ref<write,T>`等を通じてcaller-visible placeを更新した場合、
call後のcurrent semantic value packageはcallee body semanticsから得られるpost-stateである。

例:

```text
fn exchange<T>(a: ref<write,T>, b: ref<write,T>) {
    swap(a, b)
}
```

について:

```text
exchange(x, y)
```

はdependency / identity stateについてdirect `swap(x,y)`と同じsemantic resultを持つ。

```text
exchange(x, x)
```

ならbody semantics上same-place swapなのでno-opである。

v0 compilerはbody-sensitive analysisをliteral inlining以外の方法で実装してよい。
exact post-stateを証明できない場合はmay-set / `Unknown`へwidenしてよいが、dependency-freeとは仮定しない。

## 18.8 function exit compatibility

normal completion / `return` edgeでcallee-local scopeが終了する時、
caller-visible memory、function result、その他edge後へsurviveするsemantic value packageが
callee-local scopeに依存していてはならない。

従ってcallee-local refをcaller-visible placeへ一時的にinstallすること自体は一律禁止しない。
return前にそのdependent current-value stateを終了・restoreできればよい。

```text
fn ok(dst: ref<write, Option<ref<T>>>) {
    local x: T
    let r = ref(x)
    let old = replace(dst, Some(r))
    use(...)
    replace(dst, old)
}
```

のようなshapeはscope-exit ruleを満たし得る。

一方、`Some(r)`をcaller-visible `dst`へ残したままreturnするpathはrejectする。


---

# 19. block

v0 では `{}` に共通する lexical body syntax を使うが、
semantic role として **lexical block expression** と **nonescaping callable block** を区別する。

どちらも first-class escaping closure ではない。

## 19.1 lexical block expression

lexical block:

```text
{
    ...
    result_expr
}
```

は control が到達した時に一度評価される。

### minimal source sequencing rule

v0 の少なくとも次のclosed block subsetについて、source sequencingを固定する。

```text
block      := '{' block_item* [tail_expr] '}'
block_item := binding ';'
            | expression ';'
            | return_item
            | continue_item
            | break_item

return_item   := 'return' expression ';'
continue_item := 'continue' '(' [continue_argument_list] ')' ';'
continue_argument_list := expression (',' expression)*
break_item    := 'break' expression ';'
```

ここで `binding` は少なくとも:

- §27.1のordinary single binding
- §27.1aのmulti-result binding
- §16.1のwhole-value aggregate destructuring binding

を含む。

規則:

- newline / CRLF は従来どおりtoken間whitespaceであり、item terminatorではない。
- non-tail `binding` / `expression` itemは `;` で終了する。
- `let` / `return` / `continue` / `break` は§21.8のcurrent structural reserved setに属し、ordinary lexical nameとして導入できない。
  従ってblock-item positionで `let` はclosed binding formのintroducer、`return` / `continue` / `break` は有効なcontrol contextでdedicated terminating itemのintroducerとして扱い、同spellingのordinary call/name interpretationとの競合を作らない。
- explicit return itemはexactly `return expression;` であり、semicolonは常に必須。
  `return(...)` をordinary function callとして解釈するsource routeは本closed profileに存在しない。
- `return expression` はtail expressionではない。block末尾でもsemicolonを省略できない。
- bare return terminatorは本closed profileに含めない。unit resultを明示的にreturnする場合は `return unit;` を用いる。
- continue itemはexactly `continue([arguments]);` であり、parenthesesとsemicolonは必須。zero argumentは `continue();`。trailing commaは許可しない。
- break itemはexactly `break expression;` であり、expressionとsemicolonは必須。bare `break;` は含めず、unit resultは `break unit;` と書く。
- `return` / `continue` / `break` itemはいずれもtail expressionではなく、block末尾でもsemicolonを省略できない。
- block末尾のsemicolon無しordinary expressionだけがtail expressionになり得る。
- tail expressionが無いnormal completionのblock resultは `unit`。
- `expression;` はそのexpressionが生成したvisible result responsibilityをblock resultへforwardせずdiscardする。
  discardされる各resultは通常のstatic `Discardable` requirementを満たさなければならない。
- `;` はlifetime end / destructor / implicit cleanupを生成しない。
- multi-result expressionの一部だけをexpression statementで捨てる機構はない。全resultをdiscardするなら全resultがDiscardableでなければならない。

この規則はblock sequencing / tail判定と、上記explicit return itemのsource integrationだけを固定する。
ordinary non-generic function declarationは§18.1で別のtop-level source profileとして固定するが、
lexical block itemへfunction declarationを追加しない。
§27.4のclosed `if`と§27.5のclosed `loop`はordinary expressionとしてこのblock grammarへ統合し、専用statement categoryは追加しない。
`if` / `loop`をnon-tail block itemとして使う場合は他のexpressionと同じくwhole expressionの後に`;`を付け、tail expressionなら付けない。
`continue` / `break` はordinary expressionではなく上記dedicated terminating block itemである。
その他general control syntax、recovery、newline-sensitive grammar等を追加しない。

normal completion 時、末尾 expression が block result になる。

末尾expressionがhidden dependencyを持つvalueなら、
block resultも同じdependencyを保持する。
blockはdependency laundering boundaryではない。

function body、`if` arm、loop の current iteration body、loan body は lexical block である。

exactly once の lexical evaluation なので、outer non-Copy binding を block 内で consume してよい。
block 後の continuation が存在する場合、その availability state は通常の control-flow join rule に従う。

### explicit return source context

`return expression;` は、semantic contextですでにidentity/signatureが既知の
**ordinary named-function body** をrootとするreturn-enabled lexical contextでのみ本closed profileのsourceとして有効である。
source `fn` declarationが存在することは要求しない。host registration等でordinary function contextを与えてよい。

ordinary lexical blockがreturn-enabled lexical contextの内部にあり、
その間にnonescaping callable blockまたはloan bodyのboundaryを跨がない場合、
そのblockもreturn-enabled contextを継承する。
従って、ordinary nested lexical blockや§26のmatch arm lexical blockから:

```text
return expression;
```

と書けば、§27.9どおりenclosing ordinary named functionを終了する。

return itemを評価するedgeでは:

- return expressionをexactly once評価し、通常のvalue-useを適用する
- function result / hidden dependencyを通常どおりtransferする
- §18.8 / §13.5aのfunction-exit compatibilityを検査する
- implicit cleanupを行わない
- そのedgeでは残りのblock item / tail expressionを評価しない
- そのedgeをnormal block / match / availability joinへ参加させない

normal outgoing edgeが一つも残らないconstructについて、
v0はbottom / never typeまたはsynthetic normal resultを導入しない。
normal result/type/availability joinは存在するnormal edgeだけに適用する。

return itemより後のsourceがそのedgeから到達不能であること自体を、
normative error / warningとするruleは本profileでは追加しない。
compilerは通常のsyntax / static checkingを行ってよいが、
unreachable textからreturn edge後のnormal availability/stateを捏造してはならない。

nonescaping callable blockまたはloan bodyへ入ると、
本revisionのreturn-enabled source profileはそこで継承を停止する。
そのcontext内の `return expression;` は本closed profileではsource-admissibleとしない。
これはfuture callable/loanのnon-local return policyを恒久的に禁止する決定ではない。
callable invocation自身のterminatorは引き続き§19.4の `leave` であり、
loanのfinal source surfaceは§13.8どおりProvisionalである。

### loop-control source context

§27.5のloop bodyへ入ると、そのloopを**nearest active loop-control target**とする。

ordinary nested lexical block、§27.4のif arm、§26のmatch armは、
その間にnew loopまたはcontrol boundaryを跨がない限りcurrent loop-control targetを継承する。
従って、それらのnested lexical block内の `continue(...);` / `break expression;` はnearest active loopをtargetとする。

nested loopへ入るとinner loopがnew nearest targetになり、outer loop targetをshadowする。

- inner `continue` はinner loop headerだけへ戻る
- inner `break` はinner loop exitだけへ流れる
- inner loopがnormal exitした後のouter lexical contextではouter loop targetが再びcurrent targetになる

labels / multi-level break / multi-level continueは本closed profileに含めない。

nonescaping callable blockまたはloan bodyへ入ると、outer loop-control targetの継承を停止する。
そのboundary内でnew loopへ入れば、そのinner loopだけがtargetになる。
従ってcallable / loan body内の `continue` / `break` がboundary外のsource loopをnon-localにcontrolすることはない。

ordinary named-function bodyもcallerのloop-control targetを継承しない。
callee source内のloop-control itemはcallee自身のactive loopだけをtargetにできる。

active loop-control targetが無いsource contextの `continue(...);` / `break expression;` はsource-admissibility errorである。

continue / break itemを評価するedgeでは、そのedgeの残りblock item / tail expressionを評価しない。
terminator後のsourceをnormative error / warningとするunreachable-code policyは本revisionでは追加しないが、
unreachable textからterminator後のnormal availability/stateを捏造してはならない。

## 19.2 nonescaping callable block

function parameter 等として渡される callable block は概念的に:

```text
{ |x: T| ... }
```

の形を持つ。

callee は call の dynamic extent 内で zero or more times synchronous に invoke できる。

- retain できない
- return / global / persistent field へ保存できない
- nested nonescaping callable parameter へ forwarding できる
- block parameter は invocation ごとの fresh binding

general closure object / heap allocationを要求しない。

nonescaping callable parameterは§13.5cのsymbolic callable summaryを持ち得る。
callerから渡されたactual blockのeffects / result dependencyはcall siteでsubstituteされる。

## 19.3 callable block capture

capture は hidden copy ではなく outer binding への lexical access である。

0..N invocation の callable blockでは、captured non-Copy binding の availability state は各 normal invocation exit で invocation entry と同じでなければならない。

したがって outer owner を一回目の invocation で恒久的に consume して二回目を不能にすることはできない。

memory mutation 等、binding availability を変えない effect は別途通常規則に従う。

captured scope/semantic dependencyはcallable block invocation environmentに保持され、
blockをcalleeへ渡すことで消えてはならない。

## 19.4 callable block result / leave

callable block invocation も normal completion 時には末尾 expressionを result にできる。

result expressionがhidden dependencyを持つ場合、
invocation resultもそのdependencyを保持する。
callable boundaryはdependency laundering boundaryではない。

callable invocation return / `leave` でinvocation-local parameter/capture scopeが終了する場合、
outer memory等へsurviveするcurrent-value stateはそのending scopeに依存していてはならない。

callee側でactual blockがまだsymbolicなら、§13.5cの`result_dependencies` / deferred compatibility obligationを用いる。

必要なら:

```text
leave expr
```

を current callable block invocation だけを終了する terminator として使用できる。

`leave` は enclosing named function から return しない。
implicit cleanup は行わない。

## 19.5 lexical block と callable block の共通性

両者は:

- lexical scoping
- expression evaluation order
- parameter/result type checking
- availability checking
- scope-bound capability rule

を共有する。

相違は主に invocation cardinality と escapeability である。

loan bodyを callable block とみなして `once block` 型を導入するのではなく、
loan は lexical block を一度評価する primitive とする。

---

# 20. requires function

## 20.1 定義

`requires fn` は、ordinary type checking / value semantics だけでは表現されない追加の caller obligation を持つ function である。

概念例:

```text
requires fn live_at(...)
```

## 20.2 call

`requires fn` call は explicit `unchecked` を要求する。

```text
unchecked live_at(...)
```

caller は documented precondition の proof responsibility を引き受ける。

違反は NewLang UB。

## 20.3 body

`requires fn` body は ambient unchecked context ではない。

body 内の unchecked operation は個別に `unchecked` を明示する。

## 20.4 ordinary safe API の責任

ordinary `fn` は caller に hidden human-proof obligation を要求してはならない。

ordinary API 内部で `unchecked` を使うことはできるが、その precondition を ordinary interface から到達可能なすべての状態で library implementation が保証しなければならない。

ordinary safe API だけを合法的に使って UB が発生した場合、原則として safe abstraction / compiler / runtime 側の bug とみなす。

v0ではmodule visibilityがDeferredなので、representation hidingによってのみ成立する「public boundary」の強制までは要求しない。

---

# 21. generic

## 21.1 基本

v0 は nominal parametric generics を持つ。

すべての generic type parameter は v0 では `Sized` とする。

実装方式はまず monomorphization を想定する。

## 21.2 generic T の既定能力

generic `T` について:

- value transfer / consume 可能
- `sizeof(T)` 利用可能
- `alignof(T)` 利用可能

以下は仮定しない。

- Copy
- Discardable
- equality
- ordering
- hash
- serialization
- any user-defined capability

## 21.3 constraint syntax

v0 では `T: Copy`, `T: Discardable`, `T: Hash` 等の明示的 constraint syntax を導入しない。

Copy / Discardable は user trait requirement ではなく compiler-known type property である。

core operation が `Discardable(T)` や `Copy(T)` を static applicability condition とする場合、
unconstrained generic `T` についてその condition は成立すると仮定しない。

したがって generic replacement API は old value を返す形を優先する。

## 21.4 definition-time checking

generic body は definition-time に可能な限り type-check する。

少なくとも:

- parsing
- lexical name resolution
- non-dependent function call
- control flow
- return
- non-Copy availability / consume state
- ordinary binding availability と Storage/slot initialization state
- non-Discardable handling
- known field access
- known conversion
- block rules

を definition-time に検査する。

## 21.4a Draft17.45 — first explicit nominal-family construction and whole-value use

**Status and scope.** PROPOSED (unmerged) until independently reviewed protected-main adoption and explicit CURRENT_SPEC selection of Draft17.45. Upon selection this subsection adds the bounded source envelope below to the existing rules of §§4.6–8, 16.1–2, 18.1, 19.1, 21.1–4, 23 and 28. It does not replace the closed builtin Array/Option or previously selected non-generic, recursive H or other ordinary source profiles. The grammar, type model and first source envelope below are distinct: a limit of the initial envelope is not a general semantic restriction on nominal generics.

Draft17.47 §16.4 provides an explicit alternative for eligible concrete instances of this family in specified ordinary product positions. The family schema and argument admission remain governed by this section and §21.4b. The closed use-context rules below govern the original profile and do not exclude the eligible §16.4 sites.

### Declaration, explicit type application and definition-time checking

Conceptual grammar for the new bounded source positions (existing token, lexical name, field-list and block rules apply):

```text
generic_nominal_decl :=
    'struct' nominal_name '<' type_parameter_list '>' '{' field_decls '}'
applied_nominal_type :=
    nominal_name '<' type_argument_list '>'
applied_construct :=
    applied_nominal_type '{' field_init_list '}'
applied_whole_binding :=
    'let' applied_nominal_type '{' field_name_list '}' '=' expression
```

The nonempty parameter and argument lists use comma-separated names and type-denoting operands respectively; arity and source eligibility are semantic checks after recognizing a well-formed list. Retain the existing field declaration, initializer and whole-pattern list punctuation and ordinary syntax errors. In the initial envelope, there is exactly one family declaration, one formal type parameter and no recursive field path. The declaration precedes the ordinary main body in the same physical input and semantic unit. It has exactly two distinct named fields, one of the resolved core type `u8` and one of that formal parameter type, in either declaration order. Family, formal, field and local names are ordinary names, not the example spellings or privileged labels. The underlying parametric model is not tied to that field pair. A valid but wider family shape, more formals, more declarations, recursive or nested generic type forms are not selected by this first source envelope.

Resolve the family declaration in the existing single semantic compilation unit and lexical namespace (§28.1–3). Do not add overloading, a module/home determined by a source file or a new reserved-name list. Register one actual semantic declaration identity F and one formal type-parameter identity P in its declaration's type scope. A use of P in a field type refers to that lexical formal, not to a second nominal declaration, value, storage location or owner. Ordinary name-admissibility and duplicate-name rules continue to apply. The formal scope does not extend into main or another declaration. Resolve non-dependent field types in the definition environment and preserve the resolved type expression, including the formal identity; do not resolve field types from concrete initializer values or the first successful instantiation. Recognize explicit application in the newly selected type-denoting construction and whole-pattern positions, not as a new arbitrary expression or generic named function call. This clause does not select applied nominal types in ordinary function parameter/result declarations, general type annotations, type aliases or other source contexts.

Validate the declaration **even if no instantiation is used**: syntactic completeness, lexical name and field-type resolution, duplicate fields, type-parameter binding and arity, and a well-formed finite nonrecursive Sized aggregate schema. Check the definition before concrete use. An unresolved field type or duplicate field is an error even if every actual use would be absent or Copy. Valid but non-selected source shapes are distinguished from invalid declarations. No instantiation-time field-name search or structural duck typing. The formal is Sized under §21.1 and admits the transfer/consume and symbolic size/alignment knowledge of §21.2. It supplies neither Copy nor Discardable, equality, ordering, serialization, nor any other capability not guaranteed by that section. No explicit constraint syntax or generic function declaration/body is added. Existing definition-time obligations of §21.4 and consuming treatment of unconstrained value-use in §4.7 remain unchanged; a concrete Copy type cannot retroactively make an invalid generic body valid.

### Canonical concrete type and layout (type-driven model)

After ordinary name resolution and exact argument arity/type validation, substitute the **resolved actual type identity** for P in the registered family field-type expressions. Conceptually:

```text
instance identity = (F, ordered tuple of resolved actual TypeIds)
concrete fields   = substitute(formal -> actual, resolved family fields)
```

Within the semantic unit all occurrences of the same declaration F and the same resolved actual arguments denote the same nominal concrete type. Distinct family declarations and different resolved argument identities remain distinct nominal types, even if fields, sizes, alignments or representations coincide. This includes `Reading<u8>` and `Reading<byte>` (§5.1a distinguishes the raw octet scalar from the integer family). A constructor or whole pattern does not mint a new instance identity just by being another source occurrence. Source names, textual type spelling, file path/offset, generated C names, incidental type-table numbers, structural field similarity and physical layout are not semantic type equality. There is no structural cast, implicit numeric conversion, or fallback from an ill-typed application to a same-shaped nominal type.

Compute concrete field types and ordinary Copy/Discardable properties from the substituted fields under §§4.6–8, including Copy implies Discardable and no positive property override. Preserve the parametric property expression before substitution. For the representative two fields `u8` and P, the properties are conjunctions of the corresponding field properties. The first two instances both have Copy and Discardable fields. Neither this fact nor the initial source eligibility permits a generic definition to assume those capabilities for an unconstrained parameter. A later legal non-Copy argument changes the properties by the same rules; it does not acquire a different type-identity scheme.

Derive the target's ordinary native layout from the actual substituted field types under §23, using actual type size/alignment and non-overlap. Each complete concrete instance has a valid storable layout, not a generic `uint8_t[2]` assumption. The implementation may monomorphize and share physical representations where semantic identity and all checks are preserved. Native struct field order, offsets, padding, representation of the whole aggregate and cross-version/foreign ABI remain opaque; do not promise identical aggregate layout merely because two actual arguments have the same scalar width. Field identity follows the actual concrete type and resolved declaration index/field, not the spelling of a generated field or its offset. Instance identity is a type fact, not a live original placement, current value, backing, Allocation, Domain, or authority.

A future independently admitted `usize` argument, for example, uses the same family substitution, identity and property rules, but requires the actual target size/alignment/layout and ordinary `usize` producer/receiver/lowering rather than truncation to an octet. A later non-Copy argument requires whole-value transfer, exact consumption and the resulting field obligations under §§4 and 16.1; the present Copy-only end-to-end slice does not establish that implementation. Neither a Layout<T> source witness nor an additional layout query, non-Copy source eligibility or arbitrary new type argument is added by these extension examples.

### Exact initial source envelope and actual byte producer

This bounded ordinary source unit has the one family above and one ordinary registered non-generic zero-parameter `fn main() -> unit`. A valid unused family with the ordinary empty/unit main is permitted and still definition-checked. For the first concrete value-use route, the two selected argument choices are the existing core types `u8` and `byte`. This is the first admission/validation boundary, not the definition of the instance model; do not encode the family, concrete type pair, or fixed sizes in the general substitution/identity/property/layout algorithm. Other well-formed Sized arguments, including `usize`, remain separate source admission decisions. Preserve the old builtin concrete type categories and ordinary scalar rules.

In a single main-body lexical scope, admit one or two independent ordinary live local originals of that family by the explicit `Name<Arg>{...}` whole construction. Each constructor has all declared fields exactly once; named initializer order is ordinary source order, not forced declaration order. Initializers in this first profile are existing explicitly typed `u8` literals or actual available named `u8`/ `byte` local values of the exact substituted field type. A `byte` field must receive a genuinely source-produced `byte`, not a `u8` with matching bits, a new literal spelling, an observer-injected value or a type assertion.

For that purpose this subsection explicitly admits the following **input-side composition** in the same main body, before the constructors and the whole pattern: an ordinary `let raw = u8(n);` followed by `let octet = byte(raw);`, using the existing explicit total `u8` to `byte` conversion of §5.6 with the actual preceding live typed `u8` binding (any valid value 0 through 255, ordinary names). When a selected `byte` instance is present, require that real named producer and use its actual `byte` result as the appropriate initializer. If no such instance is present, the `u8`-only profile needs no octet producer. This explicit composition is a source selection in this subsection, not an assertion that the old compiler's bounded octet selector already supports a whole-pattern body. No new byte literal, implicit conversion, arbitrary inline conversion, dependent call, second conversion, conversion after destructuring, additional helper or nested block is required or selected here. Preserve existing ordinary lookup and conversion applicability; do not take a failed ordinary call as permission to fall back to a privileged conversion. The source is straight-line with the existing unit normal completion.

After the constructors, admit one whole-value binding with an explicitly applied nominal type and a simple live local original of that exact type as RHS, in the **same** lexical scope. Use §16.1's whole-field shorthand, all declared fields exactly once, fresh distinct ordinary local names, no nested/rest/renaming patterns and RHS evaluated once. No second whole pattern in that scope (or another scope) is selected by this first envelope. Require the actual RHS semantic type to equal the pattern's resolved concrete nominal type, including its resolved argument. Do not infer the pattern type from the RHS or from the spelling or layout of the fields. Check type and field validity before successful fresh binding installation; an ill-typed pattern must not partially bind fields or redirect to another type. This first slice needs no generalized projected field read, ref operand, write loan, partial move, generic function or extra result context.

The whole destructuring uses the existing ordinary value-use semantics. With Copy instances the RHS value is copied and the actual original remains Available. All actual field packages, including dependencies, follow the whole Copy into their fresh receivers. A later admitted non-Copy whole binding would consume the actual whole original and transfer each constituent exactly once, with each resulting responsibility checked; no partial moved binding, hidden Drop, or relaxation of scope/availability is introduced. A local placement/child is an actual fresh original/derived place under ordinary rules, never a copy of root or backing authority. A type registration does not mint any such authority.

Use the actual resulting scalar binding(s) as ordinary typed local Copy initializers (one named Copy per field suffices), and end normally with unit. Copy type follows the resolved actual field, not an implicit cast or a required output annotation. No subsequent conversion, call, extra loan, output, ABI or mixed control-flow profile is needed in this slice. The actual source-produced field values and their typed Copy def-use are the discriminating observation, not successful declaration alone.

### Representative sources and exact coexistence scope

The following are proposed source witnesses after selection; no current implementation or native result is claimed. Names, literals and field order are examples, not admission criteria.

One concrete `u8` instance:

```newlang
struct Reading<T> {
    reserve: u8,
    active: T,
}

fn main() -> unit {
    let r = Reading<u8>{reserve: u8(11), active: u8(67)};
    let Reading<u8>{reserve, active} = r;
    let saved_reserve = reserve;
    let delivered = active;
    unit
}
```

The actual Copy receivers have types `u8` and `u8` and values 11 and 67. One concrete `byte` instance:

```newlang
struct Reading<T> {
    reserve: u8,
    active: T,
}

fn main() -> unit {
    let raw = u8(143);
    let octet = byte(raw);
    let s = Reading<byte>{active: octet, reserve: u8(29)};
    let Reading<byte>{reserve, active} = s;
    let saved_reserve = reserve;
    let delivered = active;
    unit
}
```

The actual source conversion produces a `byte` of value 143, then the actual named initializer, whole pattern and named Copy retain the `byte` type and value. The reserve is a distinct `u8` with value 29. The reversed initializer order still resolves the fields by declaration identity.

One exact same-unit coexistence witness:

```newlang
struct Reading<T> {
    reserve: u8,
    active: T,
}

fn main() -> unit {
    let raw = u8(143);
    let octet = byte(raw);
    let r = Reading<u8>{reserve: u8(11), active: u8(67)};
    let s = Reading<byte>{active: octet, reserve: u8(29)};
    let Reading<byte>{reserve, active} = s;
    let saved_reserve = reserve;
    let delivered = active;
    unit
}
```

Both concrete originals are live in the same ordinary main lexical scope, of distinct concrete nominal types; both constructors are checked and evaluated in source order. There is only **one** whole pattern introducing `reserve` and `active` in any such program. In a separate otherwise identical source replace that entire binding by `let Reading<u8>{reserve, active} = r;` to consume the other instance's actual field values (11 and 67) in the same scope. In each positive the matched original remains Available under Copy. This yields separate end-to-end observations of both concrete types in the same-unit environment without a second pattern, duplicate shorthand names, a special shadowing policy, an extra function or sibling block composition. A separate same-argument two-original variant checks canonical type reuse with distinct real placements. End of scope uses ordinary Discardable semantics, with no implicit resource cleanup rule.

### Validation layers, evidence and stopping boundary

Retain the separation of syntactically well-formed candidate recognition, definition-time validation, name/type/arity resolution and source eligibility. A valid unused declaration, resolved matching whole pattern and actual typed named Copy are not interchangeable checkpoints. For otherwise eligible single-fault controls:
- unresolved formal/field type, duplicate field, and ill-formed definition are rejected at definition checking even without use; a malformed token/delimiter may be a syntax error;
- wrong arity of a well-formed type application (e.g. a two-argument application of the one-parameter family), unresolved argument type, or a wrong actual field type is a semantic error, with no structural or alternate interpretation fallback;
- constructor and pattern missing/duplicate/unknown field names are rejected by the existing field rules; the normal fresh-binding rules are retained;
- in the coexistence witness, change **only** the whole pattern's applied type from `Reading<byte>` to `Reading<u8>` while keeping RHS `s`. The names are fresh because there is no earlier pattern. Reject at semantic exact-type checking, even for equal field values and same-layout instances. A refusal solely from a duplicate binding or the initial generic syntax fence is not that identity test;
- a well-formed application to a further Sized argument not selected here is a source-eligibility limit, not a declaration that the type is generally unsound. No new diagnostic order is required for compound errors.

The source-issued evidence must relate the actual family/formal and resolved concrete instance, its exact fields/types/properties and layout, original placement and fixed child identities, ordered actual initializer packages (including the named octet producer), whole value-use and actual fresh field bindings and named scalar Copy. Reuse the existing ordinary nominal, aggregate and checked value-flow rules. Do not promote equal bits, a printed TypeId, host-seeded instance or C representation into proof of nominal identity or original provenance. Wrong instance/field/original/package substitution, missing source relationships and unavailable or ended dependencies must fail closed before C17. No new trusted root/Allocation/Domain/authority issuer is authorized. Resource/registration/substitution failure and rollback must not leave a partly published type or artifact or overwrite an existing named output. Exact C carrier/field correspondence follows the target layout of the concrete types; using a shared scalar C representation for the two core octet types must not erase the NewLang types. Preserve separate unmodified C17/native and passive observation evidence, observe actual typed producer, initializer, whole value, Copy field receivers and later Copy where possible, and record observation limits rather than synthetic expected values. Later implementation and independent validation need separate authorization.

**Non-admissions/no foreclosure.** No generic function body, dependent associated lookup/registration syntax, `Self<T>`, receiver/module/privacy, type inference, specialization, trait or constraint, generic raw Storage/Array/span/ref/ptr or owner mechanism, separate compilation or ABI is selected here. In particular, ordinary concrete source uses do not create an associated-function set entry by matching a name; §§21.5–8 remain as before. The earlier generic property, definition-time, ownership, layout and existing source-profile rules remain unchanged. If the selected source needs a new trusted issuer, an incompatible lookup/authority change, or a materially separate producer/consumer capability that cannot be kept within the explicit named-input and typed Copy envelope, HOLD for Coordination. The next admission may choose a different-layout argument using the same type-driven model, or a later post-pattern conversion, rather than accumulating per-example special cases.


**Draft17.46 signpost.** Upon reviewed protected-main CURRENT_SPEC selection of Draft17.46, §21.4b extends the initial §21.4a argument and initializer eligibility by one concrete argument, within the same source envelope. The historical initial choices and examples above are preserved; the additional `usize` route is not a general instantiation or source-admission rule.

## 21.4b Draft17.46 — one additional usize argument in the nominal-family source envelope

**Status and scope.** PROPOSED (unmerged) until independently reviewed protected-main adoption and explicit CURRENT_SPEC selection of Draft17.46. Upon selection this subsection is the sole additive extension to §21.4a's initial argument and initializer eligibility. All its declaration/definition-time checking, lexical type application, exact field resolution, whole construction, whole-value pattern, actual typed scalar Copy, scope and responsibility rules continue to apply. In particular, the historical §21.4a statements about the initial two arguments describe that initial selection, not an exclusion overriding this subsection.

Draft17.47 §16.4 also applies to otherwise eligible concrete instances with the additional resolved `usize` argument. This subsection's narrower literal and placement requirements continue to govern its original profile. §16.4 supplies the wider ordinary use positions and retains all existing type and target checks.

### Additional concrete argument and exact source boundary

Admit the already existing resolved core type `usize` as one additional actual type argument of the same one-parameter nonrecursive family. The declaration is still exactly the §21.4a family with one formal (implicitly Sized), one fixed resolved core `u8` field and one field of that formal, in either declaration order, in the same single physical input and semantic unit with the ordinary registered zero-parameter `fn main() -> unit`. A valid unused family must still be checked at definition time. No declaration, name, type application, property or layout rule is replaced.

The newly admitted dependent field of an instance with resolved argument `usize` must be initialized by a **direct ordinary explicit typed decimal `usize(n)` literal expression**. Its mathematical nonnegative value must be representable in that actual target's `usize` range under §6. No truncation, wrapping, saturation, reinterpretation of a `u8`/ `byte`, or conversion from a different scalar is admitted in this route. Use the existing literal and lexical applicability rules; neither the literal value nor the family/formal/field/local name nor field position is a selector. The literal is a value operand, not a type argument or a layout witness. A value greater than 255 is an important validation discriminator, not an admission minimum. No target-independent larger minimum range is added.

Retain the §21.4a fixed `u8` field initializer rules and all original `u8` and `byte` argument/initializer forms. For `byte`, require the same actual named input producer `let raw = u8(n); let octet = byte(raw);` before construction, with its actual result supplying the dependent byte field. No conversion is introduced for `usize`; no octet producer is required for a unit with only `u8`/ `usize` instances. Do not extend `byte` input to direct byte literals, or allow a named `usize` initializer, conversion, arithmetic, call or block merely because it would have the correct type. Well-typed but nonliteral `usize` producers remain outside this source envelope.

The bound on original placements is unchanged: one or two independent direct whole constructions of **the same family in total**, in the single main lexical scope. Each resolved argument may independently be `u8`, `byte` or `usize`, including two constructions with the same argument. There is no per-argument allowance and no three-original or third-instance coexistence extension. If any `byte` construction is present, the previous single named octet producer requirement applies to the entire unit, and its ordinary Copy may supply the eligible byte fields under §21.4a. No second conversion, additional declaration/body or producer context is selected. Existing one/two-original `u8`/ `byte` sources are not narrowed.

For each constructor use all declared fields exactly once and evaluate the actual initializer expressions once in written source order (§7, §16.2). After the constructions, use one whole binding `let Name<Arg>{fields} = original;` of the exact resolved type of its actual live simple RHS local, all fields exactly once and fresh ordinary shorthand names, in that same scope. At most one whole pattern in the unit, not one per concrete type or per original. Use the resulting actual scalar bindings as the existing ordinary typed local Copy initializers (including the `usize` receiver when the selected original has that argument). No downstream conversion, arithmetic, helper, extra block, projection, write/loan or additional value-use context is newly selected.

### Reuse of type identity, field substitution and value semantics

Resolve the argument in the ordinary type-denoting context and use the §21.4a canonical identity (actual family declaration F, ordered tuple of resolved argument identities). A `usize` instance is not a new family, a separate hard-coded record, a scalar alias or a distinct instance at each constructor. Different arguments remain different nominal types regardless of their runtime representation or equal scalar values. Same argument reuse shares the concrete semantic type, never the original value, placement, fixed child identity or owner authority. Resolve the fixed field type and formal once in the declaration environment, substitute the actual argument in the formal-dependent field, and derive Copy/Discardable from the actual constituents under §§4.6–8. Both actual constituents here are Copy and Discardable; this does not establish those properties for an unconstrained formal at definition time. Under §§4.7 and 16.1 the exact whole pattern copies the actual whole value and installs all actual field packages into fresh bindings, preserving the original's availability, field correspondence, dependencies and values. The subsequent local Copy of a `usize` field has static type `usize` and its actual mathematical value, not `u8`, `byte` or a value masked to eight bits.

### Target-associated layout requirements (reuse §23, not a new ABI)

The concrete instance layout uses the actual substituted field types, their target-dependent sizes and alignments, valid typed placement, non-overlap and aggregate padding/alignment under §23. An actual argument's representable range is not its size or alignment. In particular neither a `SIZE_MAX`/width fact nor the compiler host's layout is sufficient evidence of the selected execution target's `usize` size and alignment. Derive the concrete aggregate layout using the existing target model and type-driven field layout computation, for both declaration orders, retaining exact declaration-field identity and the actual target-private representation mapping. No assumption that the fields have a common width, no octet-pair layout template for the wider type, and no per-family or per-example layout special case.

For the selected direct C17 backend using its existing `size_t` representation of `usize`, establish sound target-associated size, alignment and value-range facts for that carrier, applicable to the actual emitted and executed C target/configuration, before certifying the instance layout. Use the actual concrete field types to compute the aggregate size, alignment and field-offset mapping of the chosen C carrier. The generated C17 must check those assumptions, including the scalar carrier size/alignment and value-range compatibility and each relevant concrete carrier's size/alignment and actual field offsets (e.g. internal C `sizeof`, `_Alignof`, `offsetof` and `_Static_assert` checks against the target-bound facts and emitted field mapping). A numeric bound alone cannot establish alignment, and target selection must not silently import unrelated host facts. A mismatch must not yield a successful executable certification. Fail closed if the necessary facts or their binding to the actual C target cannot be established. The method and cost of obtaining and retaining those facts in the existing compiler target model belong to separately coordinated implementation; a new ABI, layout authority, or a materially different target contract requires C reconsideration. No source-visible fixed offsets or required declaration-order memory layout: §23 allows implementation layout choices with correct correspondence. No fixed 8-byte size/8-byte alignment, 16-byte aggregate or other measured host constants become a language requirement. Padding is not a semantic value and the Copy is not raw-byte-copy. The assertions are target-private C checks, not a NewLang `offsetof` operation, new source layout query, `Layout<T>` materialization, foreign ABI promise, or allocator witness.

### Representative sources (predictions; target must represent the literals)

One wide original, with the fixed field first and initializer order reversed:

```newlang
struct TaggedCount<T> {
    tag: u8,
    length: T,
}

fn main() -> unit {
    let packet = TaggedCount<usize>{length: usize(300), tag: u8(19)};
    let TaggedCount<usize>{tag, length} = packet;
    let saved_tag = tag;
    let delivered = length;
    unit
}
```

The actual receivers and subsequent Copies have types `u8` and `usize`, values 19 and 300. The original remains Available. The 300 observation must not be replaced by an octet value, an expected constant detached from the actual field, or a type registration alone.

One mixed pair, with the dependent field first:

```newlang
struct Counted<P> {
    amount: P,
    marker: u8,
}

fn main() -> unit {
    let narrow = Counted<u8>{marker: u8(21), amount: u8(35)};
    let wide = Counted<usize>{amount: usize(511), marker: u8(47)};
    let Counted<usize>{amount, marker} = wide;
    let delivered = amount;
    let saved_marker = marker;
    unit
}
```

Two distinct concrete types and two distinct originals coexist; the whole pattern selects the actual wide original and observes 511 and 47. In a separate otherwise identical source change only the whole binding to `let Counted<u8>{amount, marker} = narrow;`; the respective actual Copy values/types are 35 and 21, both `u8`. Each program has exactly one whole pattern and both constructors, and a wrong pattern type with the same RHS is a semantic exact-type error.

One mixed byte/wide pair, preserving the actual named octet producer:

```newlang
struct Entry<V> {
    marker: u8,
    count: V,
}

fn main() -> unit {
    let raw = u8(143);
    let octet = byte(raw);
    let small = Entry<byte>{count: octet, marker: u8(29)};
    let wide = Entry<usize>{marker: u8(53), count: usize(513)};
    let Entry<byte>{marker, count} = small;
    let saved_marker = marker;
    let delivered = count;
    unit
}
```

The actual result of the named conversion is a `byte` of value 143; its type and value survive the whole pattern and Copy. In a separate otherwise identical source replace the whole binding by `let Entry<usize>{marker, count} = wide;`, observing 53 and 513 with the corresponding types. Both existing and new literal/producer contexts retain their applicability.

A same-argument reuse control is a separate variant of the Counted example: replace the narrow constructor by `let narrow = Counted<usize>{marker: u8(21), amount: usize(301)};`. Select either original in separate sources with the one exact `Counted<usize>` whole pattern. The concrete semantic type is shared, the live originals/children and their actual values 301/21 and 511/47 are distinct. An equal-value variant (matching both values) must still preserve distinct original and child evidence. Field names, order, literal choices and this source spelling are examples, not whitelist keys. For all these illustrative values the selected target must satisfy the ordinary literal range check.

### Validation layers, implementation correspondence and STOP

Keep §21.4a's separation of syntactic recognition, independent definition checking, lexical resolution/argument arity, semantic type and field checks, positive source eligibility, layout/evidence and backend implementation. In otherwise valid single-fault inputs:

- Keep the existing declaration and whole-pattern errors, including invalid unused definitions and unknown/duplicate/missing initializer or pattern fields. Wrong concrete pattern type with unchanged actual RHS must reach exact-type rejection, even when both types would have matching representation or values. For the mixed examples change only the pattern's argument (e.g. `Counted<u8>` with RHS `wide`) and retain fresh local field names.
- A wrong dependent initializer type (e.g. `u8(19)` for a `usize` field, or a valid `usize(19)` for the fixed `u8` field) is a semantic field type error, not a valid coercion or fallback to another concrete type; range failure of an otherwise direct typed `usize` literal is the existing literal error. Well-formed wrong type/field inputs must reach the applicable semantic check rather than being treated as unrecognized source solely for having that wrong type.
- A well-typed named `usize` producer, nonliteral arithmetic or call in the dependent initializer is outside the selected source profile. A later helper or arithmetic/conversion after the whole pattern, additional whole pattern/original or further resolved argument remains a separate source decision. Do not count such a source fence as evidence of an unsafe type, or change diagnostic precedence for compound faults.

Require genuine source-issued evidence linking family/formal/resolved argument, substituted field types and concrete derived properties/layout, actual original and fixed children, each ordered actual typed initializer (including the direct mathematical `usize` value and any existing named octet producer), the actual exact whole pattern and field receivers and their subsequent typed Copies. A successful declaration, scalar range receipt or equal displayed value is not proof of the entire relation. Preserve ordinary identity, currentness, dependency, availability, placement and rollback checks. Distinguish same-type reuse and separate actual originals; reject wrong source/type/field/index/original/package/world substitutions or missing evidence before backend. Keep the existing fail-closed and no-clobber rules, including reached resource/OOM registration/instance/checked-output failure and restoration; no new authority/issuer is selected. Separately validate actual target facts and emitted C correspondence, including actual wide values above 255, both field declaration orders, mixed/same-argument originals, the old u8/byte controls, and the negative layers. Separate strict unmodified C17/native from passive observation derivatives; retain actual operand/receiver observations and honestly report optimized-away or inaccessible observations. No test execution, evidence production or implementation approval follows from this text.

**History / no foreclosure.** KEEP DI-030 and §§4.6–8, 6, 16.1–2, 21.1–4a, 23, 28 and the historical decisions on punctuation/lexical/associated distinction, existing builtin and plain nominal categories, and allocator/layout/ABI limits (DI-001–005, DI-009, DI-016/017). The prior same-layout u8/byte evidence is not generalized proof of a different-layout instance. The direct-literal choice is the smallest new input in the observed profile; the P2123 preparation on Draft17.45 reports an initial NOMINAL-ARGUMENT-PROFILE refusal, separately bounded producer/body/helper gates, and lack of a known ordinary usize layout, not a contradiction of the core generic model. A standalone scalar and known-call scalar route already suffice when a record is unnecessary; the plain mixed-width nominal record is itself not admitted by the older exact two-u8 declaration slice. This extension is a concrete family source admission, not a reason to encode special per-argument semantics. DEFER the named wide producer, nonliteral initializer, later consumer composition, other type arguments, general fields/loans, generic functions, dependent associated registration, non-Copy, new layout query/API/ABI and new ownership/issuer. Future source admission uses the same model. HOLD for Coordination if the target facts cannot reliably be bound within the existing model, the source/evidence requires a new authority or incompatible prior rule, or costs exceed the bounded contract. Product GO #624 PAUSED / H1 HOLD.


## 21.5 dependent named function call

generic type に依存する **unqualified named function call** だけは instantiation-time まで resolution を遅延できる。

例:

```text
hash(key, seed)
equal(a, b)
```

unknown generic field access 等を遅延してはならない。

```text
x@foo
```

で `T` に `foo` field があるかを instantiation-time に調べる structural duck typing は v0 に入れない。
これは`@`をgeneral generic field lookupへ開くものではない。

## 21.6 associated lookup

dependent unqualified call:

```text
f(x, ...)
```

は第一引数の outer nominal type を dispatch type とする。

第一引数が `ref<...,T>` 等なら referent 側の nominal type を使う。

multi-dispatch は行わない。

## 21.7 associated function coherence

各 nominal dispatch type は、semantic に自身の **associated-function set** を所有する。

associated function declarationはdefinition-timeに:

```text
AssociatedWith(function, dispatch_nominal_type)
```

相当の一意なregistrationを持つ。

dependent associated lookupは:

```text
dispatch nominal type
    -> that nominal type's associated-function set
```

だけをcandidate sourceとする。

global lexical namespaceを同名functionについてscanしない。
future import setもassociated candidate setを拡張しない。

v0ではassociated registrationの最終surface syntaxを固定しないが、
registration自体はexplicit semantic relationであり、偶然同名のfree functionをcandidateにしない。

future module systemでは、このassociated setのregistration locationを
dispatch nominal typeのdefining module/homeへ制限してよい。

ただしmodule導入によってcandidate ownership ruleそのものを変更しない。

外部 nominal type に新しい semantics をopen-endedに追加するmodelはv0に含めない。
必要なら nominal wrapper / newtype を使う。

## 21.8 ordinary / future qualified lookup

v0ではordinary non-dependent nameはsingle compilation unitのlexical namespaceからlookupする。

ただし§4.9のdistinguished core spelling `unit` は例外であり、
ordinary lexical candidate setへ入るpredeclared bindingとして扱わない。
value expression `unit` は直接core singleton valueを表し、ordinary lexical bindingでshadowできない。
ordinary lexical namespaceへ `unit` を導入するsource formはname-admissibility errorとする。

この例外は `unit` のtargeted source ruleであり、
他のordinary nameについてbuiltin-first lookupやgeneral reserved-name tableを導入しない。

### current structural source-word reservation

current closed source profileでは、次のsmall structural setを
**ordinary lexical namespaceへ導入できないsource spelling** とする。

```text
fn
let
return
match
if
else
loop
continue
break
```

このsetはcurrent v0 source grammarの骨格を作るdeclaration / binding / control / expression introducer / branch delimiter / loop terminatorだけを対象とする。
general future keyword inventoryではない。

ordinary lexical name admissibility、lexer token class、member namespace、semantic lookupは別段階である。

- lexerは `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` を他のwordと同じtoken classで表現してよい。
  dedicated keyword token kindはnormative requirementではない。
- ordinary function name、parameter、ordinary local binding、loop parameter、multi-result receiver、
  aggregate destructuringが導入するfresh local、match payload binding等、
  ordinary lexical namespaceへnameを導入するsource formでは上記spellingを使用できない。
- source parserは、上記spellingをordinary lexical nameとして到達可能に保つための
  distinguishing-shape / backtracking / fallback semanticsを提供する必要がない。
  current grammarでstructural source roleを持つ位置では、そのstructural meaningを持つ。
- malformed `fn` declaration、`let` binding、`return` item、`match` expression、
  `if` expression / `else` delimiter、`loop` expression、`continue` item、`break` itemを
  同spellingのordinary lexical name / free-function callとしてfallback解釈して別のvalid programへ変えてはならない。
- field name / variant name / member label等、ordinary lexical namespaceではない別namespaceまで
  本ruleだけで一律に予約しない。
  ただし、そのmember/payload spellingをfresh ordinary lexical bindingへ受けるsource formでは
  receiver binding nameとして上記spellingを使用できない。

§4.9の `unit` は本structural setに含めない。
`unit` もordinary lexical namespaceへ導入できないが、
core singleton type/valueを直接表すdistinguished core spellingであり、reservationのsemantic reasonが異なる。

本区別により、狭い文法位置だけで意味を持つtype/modifier-like wordまで自動的にordinary-name reservationへ昇格させない。
例えばcurrent frontendでtype/loan syntaxに現れる `ptr` / `ref` / `read` / `write` / `exclusive` / `using` 等は、
それぞれのclosed grammatical positionのruleに従い、本structural setへ自動追加しない。

### Draft 17.38 C832 — contextual `unchecked` without global name reservation (CURRENT_SPEC選択時の限定SOURCE採用)

`unchecked` は上記small structural reserved setに追加しない。
§8.2の一つの`unchecked ref_from_ptr(read,p,stable)`だけを、
`unchecked`の直後に選定済みcore expression
`ref_from_ptr` の正確なread-mode call形が続く**expression context**で
解釈する。これはordinary lexical lookupや一般callを上書きしない。
他の場所では既存のordinary-name eligibility/lookupに従い、
`fn unchecked(...)`、`let unchecked = ...`、parameter名
`unchecked`や`unchecked(x)`は他のsource制約を満たせば許される。
`unchecked(x)` は単なるordinary callであり、
operation-local author-assumptionを黙示しない。

一度上記contextual prefixとして認識された場合、
`unchecked ref_from_ptr(write,p,stable)`、欠落した`stable`、
不正なarity/modeや不適格operandは正しいSOURCE/semantic errorとし、
`unchecked`というordinary functionや無修飾`ref_from_ptr`
へのfallbackで曖昧さを隠してはならない。
本限定はglobal keyword policy、unchecked block、
general ordinary/requires calls、associated lookupやmember names
の選定を行わない。

Draft 17.17でexact loop source closureとともに `loop` / `continue` / `break` を追加した.
将来new structural source wordをordinary lexical namespaceから予約する場合は、そのfeature導入時に個別に裁定する。

dependent associated lookupとordinary lexical candidateを同一candidate setに混ぜない。

§18.1のordinary non-generic `fn` declarationはordinary lexical function candidateだけを導入する。
同じspellingがnominal typeのassociated-function setにも存在してよいが、
non-dependent ordinary callのcandidate setとdependent associated lookupのcandidate setをmergeしてはならない。
§18.1のsource `fn` 自体にはassociated registrationの意味を持たせない。

future module systemでは:

```text
module::f(x)
```

等のqualified ordinary lookupを追加してよい。
これはfuture qualificationの概念例であり、現revisionは
§26のclosed sum constructor以外の`::` source lookupをadmitしない。

ただしqualification / importはordinary lexical lookupの機構であり、
§21.7のassociated-function ownership/candidate setを暗黙に拡張してはならない。

## 21.9 overlap / ranking

v0 では:

- specialization なし
- overload ranking なし
- implicit conversion-based candidate selection なし
- backtracking なし

overlapping associated generic definitions は definition-time error。

## 21.10 dependent result type

dependent call を遅延可能とするためには、complete expected result type が generic definition-time に一意に決まっていなければならない。

その type expression は generic parameter を含んでよい。

例:

```text
let h: u64 = hash(key)
let x: Option<T> = next(...)
return convert(...)  // enclosing return type が expected type を与える場合
```

compiler は associated candidate search の結果から dependent call result type を推論しない。

v0 は associated output type inference を持たない。

## 21.10a dependent semantic summary

associated targetがinstantiation-timeまで未確定なdependent callでは、
calleeのsemantic effect summaryだけでなく、caller-visible post-current-value dependency / semantic identity stateも
definition-timeには未確定でよい。

そのcallがlive semantic dependencyと共存できるか、scope-exit compatibilityを満たすか、
後続safe operationに必要なidentity / backing relationをpreserveするかをdefinition-timeに決められない場合、
§13.5cのdeferred semantic compatibility obligationを記録する。

instantiation-timeにcandidate / body or summary / relative-place substitutionを確定し、
通常のconflict algebra、post-state、scope-exit ruleで検査する。

unknown post-stateをdependency-free / known identityとみなしてはならない。
このためだけにgeneric lifetime / effect / post-state constraint syntaxを追加しない。

## 21.11 inferred requirements

generic body から抽出される dependent operation requirements は public generic API contract の一部である。

例:

```text
fn find<K,V,Seed>(...)
```

に対して、

```text
requires at instantiation:
    hash(ref<read,K>, ref<read,Seed>) -> u64
    equal(ref<read,K>, ref<read,K>) -> bool
```
のような requirements が得られる。

public generic body 変更によって requirement が増えることは breaking API change とみなす。

dependent semantic compatibility obligationもpublic generic contract metadataの一部になり得る。
body変更によってよりstrongなsemantic preservation requirementが必要になる場合もsource-breakingになり得る。

compiler / docs / IDE は requirements / deferred semantic obligations を可視化できることが望ましい。

v0ではgeneric bodyをsame semantic compilation unit内で直接参照・instantiateしてよく、
stable serialized generic interfaceを要求しない。
future separate compilationではbody / typed semantic IR / equivalent semantic representationをtransportしてよい。

---

# 22. generic container と non-Discardable

v0 の generic container は、element が non-Discardable でも成立する API を優先する。

原則:

- insert/push: non-Copy value-use により ownership transfer
- fallible insert: failure 時に ownership を caller へ返す
- remove/pop: ownership を返す
- replace: old value を返すため non-Discardable T にも成立
- overwrite/store without old value: `Discardable(T)` が compiler-known の場合のみ
- drain: block へ ownership transfer
- teardown: consumer block へ ownership transfer
- backing deallocation: all live elementsを終了/transferし、
  outstanding claim / borrowを閉じた上でrooted region responsibilityをconsumeしてwhole raw Storageを返し、Allocationと共にdeallocate

`clear()` のように element ownership を消す API は generic T では自動的には成立しない。

将来、trailing block omission を empty block の syntax sugar として扱う余地を残す。
v0 では必須ではない。

---

# 23. aggregate layout

ordinary native struct layout は opaque とする。

保証するもの:

- field existence
- field type
- field non-overlap
- safe typed projection

保証しないもの:

- field order
- field offset
- padding location
- tail padding
- cross-compiler stable ABI
- cross-version stable ABI

compiler は field reorder を行ってよい。

## 23.1 sizeof / alignof

`sizeof(T)` は target-dependent compile-time `usize` であり、storable T representation が占有する bytes を返す。

`alignof(T)` は T lifetime 開始に必要な alignment を返す。

すべての storable type について:

```text
sizeof(T) >= 1
```
を保証する。

### compiler-provided generic layout knowledge

opaque generic `T` をraw storage上へ配置するlibrary codeのために、
compilerはtarget-dependentなlayout factsをsymbolically提供し、concrete instantiation後に確定してよい。

最低限必要なknowledgeはconceptually:

```text
size(T)
alignment(T)
element stride(T)
```

である。
v0 native arrayではadjacent element strideは既存ruleどおり`sizeof(T)`である。

このknowledgeをsource/API上で:

```text
Layout<T>
```

等のopaque witnessへpackageすることを許すが、exact spelling / runtime representationはProvisionalである。
compilerはwitnessをruntime materializeせずcompile-time eraseしてもよい。

layout knowledgeは:

- `Allocation` authorityではない
- `Storage` / `slot<T>` occupancy responsibilityではない
- ptr provenanceではない
- particular value / loanへのsemantic dependencyではない

従って、witnessをCopy可能に実装してもmemory authorityは複製されない。

ordinary opaque nominal `T`についてlayout knowledgeを提供しても、次を公開したことにはならない。

- field offset
- padding location/map
- field order
- C-compatible aggregate layout
- cross-compiler / cross-version stable ABI

sourceがopaque aggregate layoutを数値で推測して`Storage -> slot<T>`を行ってはならないが、
compiler-provided layout knowledgeを使ってsize/alignmentを満たしたstorageを準備しtyped placementへ接続することは許される。

§23.1の`sizeof(T) >= 1`をDraft 17.3でも維持する。
zero-sized semantic valueの存在とは別に、zero byte extentへ複数のindependent storable object responsibilitiesを重ねる一般mechanismはv0 raw-storage coreへ導入しない。
future zero-sized storable typeを導入する場合はbyte extentとlogical object multiplicityを別に定義しなければならない。

## 23.2 padding

padding は semantic value の一部ではない。

- initialization state を持たない
- value equality に参加しない
- semantic assignment/copy で bitwise preservation を保証しない

typed semantic copy と raw byte copy は同義ではない。

## 23.3 offsetof

ordinary struct に対する core `offsetof` は v0 では提供しない。

typed field projection を使用する。

---

# 24. bytes / raw Storage / typed object

byte storage は latent typed object ではない。

safe な:

```text
bytes -> ref<S>
```

overlay は提供しない。

wire / disk / network format は byte sequence と explicit encode/decode operation で扱う。

v0 では packed struct / unaligned field ref / general representation overlay を core に入れない。

## 24.0 raw representation state

raw backing bytes は abstract machine 上で常に **representation state** を持つ。

scalar observationのvalidityとして、各raw byteはconceptually:

```text
RawRepValidity =
    Defined
  | Unspecified
```

のいずれかである。

`Defined` は、そのbyteがruntimeで一つのwell-defined 8-bit representation valueを持つことを意味する。
これはcompilerがそのexact constantを知っていることを意味しない。
説明上、actual runtime valueも併記して:

```text
DefinedByte(runtime-value)
Unspecified
```

と表記してよい。

fresh allocation や object lifetime end 直後など、
まだtyped semantic valueとして解釈されていないraw bytesのrepresentation stateは
**Unspecified** でよい。

`copy_raw_bytes` はこのrepresentation stateをtyped valueとして解釈せずに転送してよい。

従って:

```text
unspecified raw representation stateをcopyする
```

ことそれ自体は:

- UBではない
- typed semantic valueのreadではない
- object initializationではない
- ptr provenanceの生成ではない

とする。

後続operationがそのbytesをtyped value / external format / integer等として解釈する場合は、
そのoperation固有のvalidity / initialization / decode preconditionに従う。

## 24.1 Storage byte length

**Provisional**

raw Storage claim の byte length を得る total observation を持つ。

conceptual signature:

```text
storage_len(
    storage: ref<read, Storage>
) -> usize
```

このoperationは:

- `Storage` をconsumeしない
- `Storage` current valueを変更しない
- subclaim / range tokenを作らない
- absolute machine addressを公開しない

offsetを扱うraw-memory operationは、原則としてこのStorage-relative lengthに対してboundsを定義する。

## 24.1a Storage start address

**Provisional**

ordinary-safe raw Storage claim のstart machine addressを得る total observation を持つ。

conceptual signature:

```text
storage_addr(
    storage: ref<read, Storage>
) -> addr
```

このoperationは:

- `Storage` をconsumeしない
- `Storage` current valueを変更しない
- `addr`以外のcapability / claimを生成しない
- ptr provenanceをmintしない
- BackingRegion identityを公開/生成しない

とする。

特に:

```text
storage_addr(a) == storage_addr(b)
```

だけから:

```text
same BackingRegion
same occupancy claim
merge(a,b) legality
Allocation matching
ptr provenance
```

を導いてはならない。

返された`addr`はCopy + Discardableなnumeric address valueとして、
元Storage claimのconsume/replacementやBackingRegion end後もvalueとして保持できる。
そのことはauthority継続を意味しない。

`storage_addr` / `storage_len` / §9.3のcoherenceにより、
generic allocatorはordinary-safe backingのstart coordinateとbyte extentを観測できる。

## 24.1b Storage scalar byte observation / update

portable explicit codecのため、ordinary-safe raw `Storage`に対してone-byte representation scalarを観測・更新するoperationを持つ。

canonical signatures:

```text
storage_read_byte(
    storage: ref<read, Storage>,
    offset: usize
) -> byte

storage_write_byte(
    storage: ref<read, Storage>,
    offset: usize,
    value: byte
) -> unit
```

両operationの`offset`はStorage-relative byte offsetである。
numeric `addr`やpointer arithmeticを経由しない。

### `storage_read_byte`

`storage_read_byte(storage, offset)` はcall entry時点で少なくとも:

```text
offset < storage_len(storage)
selected backing permits ordinary raw read
selected raw representation byte is Defined
```

をpreconditionとする。

selected representation stateがconceptually:

```text
DefinedByte(b)
```

ならresultはsemantic `byte` value `b` である。

`Unspecified` byteに対するordinary-safe scalar readは **not applicable** とする。
`Unspecified`をarbitrary semantic byteへ変換してはならない。
compilerがDefined preconditionを証明できなければ§8に従いcompile errorとし、
programmer / platform contractが成立を保証できる場合だけexplicit `unchecked`でproof responsibilityを引き受けられる。
falseなDefined assumptionはprecondition violationである。

readはraw representationを変更せず、Storage valueをconsume / replace / split / mergeしない。

### `storage_write_byte`

`storage_write_byte(storage, offset, value)` はcall entry時点で少なくとも:

```text
offset < storage_len(storage)
selected backing permits ordinary raw write
```

をpreconditionとする。

selected byteのpre-state validityはDefined / Unspecifiedのどちらでもよい。
normal completion後:

```text
RawRepState(offset) = DefinedByte(value)
```

となる。

selected byte以外のraw representation stateは保存する。

writeもStorage valueをconsume / replace / split / mergeせず、Storage claim identity / range / BackingRegion relationを変更しない。
従って`copy_raw_bytes`と同様に`ref<read,Storage>`を使用する。

ここで`ref<read,Storage>`の`read`は **Storage semantic valueへのcapability mode** であり、
そのclaimがauthorizeするbacking bytesをread-onlyにする意味ではない。
ordinary raw-write permissionはBackingRegion access propertyとして別に要求する。

### raw-vs-typed boundary

`storage_read_byte` / `storage_write_byte` はそれ自体では:

- typed object lifetimeを開始・終了しない
- `ValuePackage`を生成・installしない
- `ptr<T>` / `ref<T>` provenanceをmintしない
- `Storage` / `Allocation` / `LifetimeDomain` authorityを生成しない
- subclaim / persistent raw range / byte pointerを生成しない

とする。

特に、あるraw rangeへtyped `T`のvalid representationと同じbyte列を書いても、
`T` object lifetimeは開始しない。typed root開始には既存のtyped lifetime-start mechanismが必要である。

またlive typed objectがoccupyするbytesとoverlapするraw `Storage` claimはordinary-safe stateでは同時に存在できないため、
このoperationをlive object representation inspectionのescape hatchとして使用できない。

### raw representation fact / function boundary

raw-definednessはauthorityではない。
compilerはsafe applicabilityを証明するため、conceptually:

```text
RawDefined(backing-or-referent, [start, end))
```

のようなhidden semantic factを保持してよい。

implementationはwhole range、prefix、interval、singleton等へsoundに近似・widenしてよい。
source-visible `RawRange` / `DefinedStorage` / raw-initialization typestateを追加せず、
mandatory runtime shadow bitmapまたはmandatory exact per-byte compiler bitmapも要求しない。

ordinary function bodyが`storage_read_byte`を含む場合、compilerは必要なbounds / raw-read access / `RawDefined` requirementを
caller-visible internal semantic summaryとしてbody-sensitiveに伝播してよい。
callerでそのrequirementを証明できなければordinary callをrejectする。
compiler precisionを失ったことを`Defined`の証拠として扱ってはならない。

programmerまたはruntime contractだけがrequirementを保証できるboundaryでは、
既存`requires fn` / explicit `unchecked` policyを使用できる。
このためにsource-visible effect / precondition annotation languageを追加しない。

### external byte-producing boundary extension point

future platform / I/O / FFI operationが実際にdefined external bytesをraw Storageへ書いた場合、
そのnormal-success semantic summaryは対象rangeについて`RawDefined`を確立してよい。

例えばcapacity `cap`のdestinationへruntime `count` bytesを書いたoperationは、適切なboundsの下でconceptually:

```text
RawDefined(destination, [usize(0), count))
```

をpostconditionとして持てる。

これはmetadataの値だけからdefinednessをmintする規則ではない。
実際にbytesを書いた、または同等のboundary contractを満たしたoperationのsemantic postconditionでなければならない。

`RawDefined`成立はStorage authority、typed lifetime、ValuePackage、ptr provenanceを生成しない。
general I/O / FFI source API自体はこのrevisionでは定義しない。

## 24.2 overlap-safe raw byte copy

**Provisional**

v0は一つのoverlap-safe raw byte copy semanticsを持つ。

conceptual signature:

```text
copy_raw_bytes(
    dst: ref<read, Storage>,
    dst_offset: usize,
    src: ref<read, Storage>,
    src_offset: usize,
    count: usize,
) -> unit
```

final keyword / named-argument spellingはDeferredである。
上記argument structureとsemantic ruleをDraft 15のProvisional coreとする。

### authority

`Storage` はaffine raw occupancy claimであり、non-Copy / non-Discardableのままである。

`copy_raw_bytes` はStorage valueをconsume / replace / split / mergeしない。
source / destinationとも `ref<read, Storage>` を通して、
**call entry時点のcurrent Storage claim** が持つ raw occupancy authority を使用する。

ここで `ref<read, Storage>` に Storage-specific current-value stability semantics は追加しない。
ordinary ref と同様に、lifetime-preserving `replace` 後もsame placeを参照し、
subsequent callではnew current Storage claimを使用する。

raw backing bytesは`Storage` semantic valueのfield/subobjectではないため、
destination bytesを書き換えることを理由に `ref<write, Storage>` は要求しない。

ordinary refはCopyかつalias可能なので、
same Storage claimをsource / destinationの両方へ渡してよい。

例:

```text
let raw = ref<read>(storage)

copy_raw_bytes(
    raw, dst_offset,
    raw, src_offset,
    count,
)
```

これは同一Storage内のoverlap-safe `memmove`相当operationであり、
overlapする二つのaffine Storage claimを作らない。

distinct Storage claimsをsource / destinationへ渡してもよい。
同じBackingRegionに属するdistinct live Storage claimsは、
既存Storage invariantにより互いにdisjointでなければならない。

### backing access property

`copy_raw_bytes` はordinary raw-memory transfer operationである。

少なくとも:

- source selection の BackingRegion access property が ordinary raw read を許す
- destination selection の BackingRegion access property が ordinary raw write を許す

ことをpreconditionとする。

volatile / MMIO / device register / target-specific side effect等、
ordinary memory copy semanticsと同一視できないBackingRegionに対しては、
target / platform-specific operationを使用する。

targetがあるspecial backingについてordinary raw transferとのcompatibilityを明示的に定義することは妨げない。

### range / bounds

offsetは各Storage claim-relativeである。

destination:

```text
dst_offset <= storage_len(dst)
count <= storage_len(dst) - dst_offset
```

source:

```text
src_offset <= storage_len(src)
count <= storage_len(src) - src_offset
```

をpreconditionとする。

このsubtraction formによりunsigned addition overflowをprecondition式自体へ持ち込まない。

`count == 0` は許可する。
zero-length selectionでは:

```text
offset == storage_len(storage)
```

をvalid end anchorとしてよい。

dynamic valueからpreconditionをestablishする場合は§8のordinary checked API / `unchecked` ruleに従う。

### semantic result

operation開始前のsource representation-state sequenceを `S` とすると、
operation後のdestination representation stateは `S` と等しい。

このtransferはraw validityもpointwiseに保存する。

```text
source DefinedByte(b)
    -> destination DefinedByte(b)

source Unspecified
    -> destination Unspecified
```

mixed rangeでも各対応byte stateをtransferする。
source / destinationが部分overlapする場合もpre-operation source snapshotに対してこの結果を保証する。

従って`copy_raw_bytes`は`Unspecified`を含むsourceをcopyできるが、
`storage_read_byte` / `storage_write_byte`の逐次compositionと一般には等価ではない。
`storage_read_byte`は`Unspecified`をsemantic `byte`へinterpretできないためである。

このoperationはそれ自体では:

- object lifetimeを開始しない
- object lifetimeを終了しない
- typed semantic valueを生成しない
- ptr provenanceをmintしない
- `Allocation` / `Storage` / `LifetimeDomain` 等のsemantic authorityを複製しない
- source / destination Storage claim valueを変更しない

backendはforward/backward copy、target intrinsic、vectorization、library `memmove` equivalent等へlowerしてよい。

non-overlap専用の第二semantic primitiveはv0で要求しない。
distinct claim identity等からnon-overlapが証明できる場合の最適化はimplementation問題である。

### dependency / effect

`ref<read, Storage>` はordinary refと同じplace capabilityであり、
そのrefがliveであることだけを理由に:

```text
Value(StoragePlace)
```

dependencyを自動追加しない。

従って lifetime-preserving:

```text
replace(ref<write, Storage>, new_storage)
```

が他のordinary aliasing ruleと矛盾しなければ、
live read refが存在していても実行できる。
その後read refはsame placeのnew current `Storage` valueを見る。

ただしold Storage current valueの:

- BackingRegion identity
- range
- `storage_len`
- access property

等に依存していたproof / condition / semantic factは、
そのcurrent valueのchangeにより既存ruleに従ってinvalidateされる。

したがって、old claimに対して成立したboundsをnew claimへ無条件に使い回してはならない。
`copy_raw_bytes` のpreconditionはcall entry時のcurrent claimについて成立しなければならない。

一方、split / merge / transfer-away等がStorage referentのlifetime終了を伴う場合は、
ordinary live refが存在する限り既存reference lifetime ruleによりそのlifetime end自体が禁止される。

authorized raw backing bytesの変更だけでは:

```text
Change(StoragePlace)
```

を発生させない。

`Value(StoragePlace)` はStorage capability valueのcurrent-value factであり、
そのBackingRegion内の全byte contentを意味しない。

これはcompiler/backendがraw backing writeをmemory effectとして無視してよいという意味ではない。
code generation / ordinary memory alias analysisでは実memory writeとして扱う。

## 24.3 typed semantic movement は raw byte copyではない

live `T` のordinary movementは従来どおり:

```text
live T
    -- take -->
T value + slot<T>
    -- initialize -->
fresh destination T
```

で表す。

`copy_raw_bytes` はlive typed objectを別placeへsemantic moveするoperationではない。

typed moveを実装時にbyte copyへlowerできる場合でも、
source semantics上はvalue transfer / source lifetime end / destination lifetime startとして扱う。

v0はこのために:

- `Relocatable`
- `TriviallyMovable`
- `Pin`
- `Unpin`

等を導入しない。

## 24.4 opaque lifetime-root relocation

**Provisional**

GC / runtime / allocator等では、
complete live object rootをphysical memory上で移動し、
かつdestinationがsource自身のbytesとpartial overlapする必要がある。

このcaseをordinary `copy_raw_bytes`や`take + initialize`へ偽装しない。

v0はlocalized privileged / `unchecked` semantic transitionとして
**opaque lifetime-root relocation** を定義する。

conceptual form:

```text
relocate_opaque(
    source_root,
    destination_location,
    runtime_layout,
    required_authorities
)
```

final source spelling、destination authority carrier、runtime metadata representation、
fresh destination location tokenのconcrete return shapeはDeferredである。

### abstract location / overlap

本節のrelocation locationは概念的に:

```text
(BackingRegion identity, byte range)
```

で識別する。

same-placeとは:

```text
same BackingRegion identity
&& exactly same byte range
```

である。

numeric machine address equalityだけではsame-placeとしない。

source / destination rangeのoverlap relationも、
同じBackingRegion identity内のbyte range relationとして評価する。
§3.1のordinary-safe BackingRegion non-alias invariantにより、
distinct live BackingRegion identitiesは本relocation semantics上はdistinct backingとして扱う。
platform-specific multi-view/alias backingはこの推論をordinary safe coreへ持ち込んではならない。

### common identification preconditions

same-place / distinct-placeの分岐を判定する前に、少なくとも:

1. `source_root` が現在liveなindependently lifetime-ending rootとそのcomplete lifetime treeを識別できる
2. runtime size / alignment / layout metadataがsource root representationと一致する
3. destination locationがlive BackingRegion内のwell-formed rangeとして識別できる

ことを要求する。

same-place判定自体はrepresentation transferを行わないため、
ordinary raw read / write access propertyを要求しない。

### same-place case

source / destinationがsame abstract location:

```text
same BackingRegion identity
+
exactly same byte range
```

ならsemantic no-opとする。

このbranchでは:

- source incarnationを維持する
- governing `LifetimeDomain` identityを維持する
- occupancy responsibilityを変更しない
- fresh destination incarnationを作らない
- old ptr tokenをこのcallだけでstaleにしない
- source lifetime-ending authorityを要求しない
- surviving ordinary ref / stability capabilityが存在していても、それだけを理由にrejectしない

same-place branchはlifetimeを終了しないため、
distinct-place relocation用のending-authority / surviving-dependency preconditionを課さない。

ただしcommon identification preconditionにfalse assumptionを用いた場合は通常の`unchecked` ruleに従う。

### distinct-place preconditions

source / destinationがsame abstract locationでない場合、
common identification preconditionに加えて少なくとも以下を満たす。

1. ordinary root-ending ruleが要求する **source rootのgoverning `LifetimeDomain` `D` への lifetime-ending authority** をcallerが持つ。
2. transition後へsurviveするlive ref / stability capability / semantic dependencyと矛盾しない。
3. destinationはrequired size / alignmentを満たす。
4. source BackingRegion access propertyがrepresentation readを許し、destination BackingRegion access propertyがrepresentation writeを許す。
5. sourceとdestinationは、same BackingRegion内でpartial overlapしてよい。
6. destinationのうちsource lifetime tree外にあるbytesには、caller/runtimeが **raw occupancy responsibility** を持つ。
7. destinationは、このtransitionでlifetimeを終了しないthird live object / lifetime treeとoverlapしない。
8. fallible allocation、metadata lookup、policy decision、callback、user operationはこのtransition開始前に完了している。

ordinary representation transfer semanticsと同一視できないvolatile / MMIO / device-specific backingでは、
platform-defined relocation operationを使用しなければならない。

ここで **raw occupancy responsibility** は新しいsource-level typeを意味しない。

具体的には:

- explicit `Storage`
- §15のrooted dynamic-region ownerが保持するvacant responsibility
- runtime / allocatorのrooted responsibility ownerからscoped transferされたraw claim

等で表現してよい。

metadataはselected rangeがvacantであるというcontainer invariantの証明材料にはなり得るが、
raw occupancy authorityのoriginではない。

### governing LifetimeDomain

distinct-place relocationはobjectのphysical locationを変更するoperationであり、
governing domain identityを変更するoperationではない。

source rootがgoverning domain `D` に属する場合:

```text
source incarnation O1 governed by D
    -- relocate -->
destination fresh incarnation O2 governed by D
```

とする。

package内に別の`LifetimeDomain` value/identityが含まれている場合のvalue transferと、
root自身のgoverning-domain relationを混同してはならない。

relocationを使ってrootのgoverning domainを別identityへ付け替えてはならない。

### occupancy responsibility conservation

distinct-place relocationはobject occupancyとraw occupancy responsibilityを保存する。

source / destination が占めるabstract backing-byte setsをそれぞれ `S` / `D` とすると:

- `D - S` のraw occupancy responsibilityをtransitionがconsumeし、
  fresh destination root occupancyへ変換する。
- `S - D` はsource root lifetime endによりrawになり、
  exactly one raw occupancy responsibilityをtransition後に持つ。
- `S ∩ D` はtransition全体を通してrelocated rootのoccupancyに属し、
  同じbytesにraw responsibilityを重複生成しない。

transition後の `S - D` raw responsibilityは:

- returned `Storage`
- caller-owned rooted dynamic-region responsibility stateへのreturn
- runtime / allocatorのrooted responsibility ownerへのreturn

等で保持してよい。

concrete carrierはsurface designに委ねるが、
semanticにはraw occupancy responsibilityが失われたりduplicateしたりしてはならない。

### distinct-place transition

abstract machine上の一つのunobservable transitionとして:

1. representationをoverlap-safeにtransferする
2. source root incarnation、source placement backing relation、source governing-domain relation、source側のplace-owned structural stateを終了する
3. destination BackingRegion/rangeにfresh root placement backing relationを作り、fresh root incarnationを開始する
4. destinationのfixed subobject incarnations、current-value fact identities、必要なconditional occurrence identitiesをordinary structural semanticsに従ってfreshに作る
5. fresh destination rootに、sourceと同じ `D` への **fresh governing-domain relation** を作る
6. source **semantic value packageだけ** をdestinationへexactly once transferする
7. §24.4のoccupancy responsibility conservationを適用する
8. old ptr tokenはvalueとして残り得るがstaleになる
9. package内のsemantic identity / authority / value-owned backing stateはtransferされ、複製されない
10. fresh destination incarnationに対応する **new provenance-bearing location token** を生成可能なstateを作る

とする。

relocationはsourceの:

```text
PlaceId
root/fixed-subobject incarnation identity
placement backing relation
current-value fact identity
conditional occurrence identity
```

をdestinationへtransferしない。
これらはdestination location側でfreshになる。

一方、semantic `ValuePackage`内部の`Storage` claim、`Allocation` authority、
ptr provenance、hidden backing dependency等はordinary value-owned stateとしてexactly once transferされる。

new destination tokenのconcrete surfaceは:

- relocation operationのreturn value
- caller-owned runtime metadataへのsame-transition update
- platform/runtime-defined result carrier

のいずれでもよい。

ただしstale source `ptr` をdestination incarnationのtokenとして再利用してはならない。

このoperationは:

- self pointer
- interior pointer
- intrusive link
- external registry
- callback/context内のold-address ptr
- arbitrary escaped ptr copy

を自動retargetしない。

address-sensitive invariantは§17.4のboundaryに従う。

### no recoverable mid-transition state

precondition validation後、relocation transition内で:

- callback
- user code
- recoverable allocation
- `Result`等によるrecoverable failure

を発生させない。

abstract machineはhalf-relocated objectをrecoverable continuationへ露出しない。

これはconcurrency atomicityではなく、single-thread v0におけるsemantic atomicityである。

## 24.5 dynamic occupancy / raw subrange

persistent raw-range capabilityはv0 coreへ追加しない。

dynamic container / runtime内部のraw subrangeをrelocationへ渡す場合も、§15のresponsibility ruleに従う。
metadataがrawであると記録しているだけでは`Storage` authorityを生成できない。

containerのrooted responsibility ownerが対象rangeのvacant responsibilityを保持している場合に限り、
privileged boundaryはそのresponsibilityをtemporary `Storage` / equivalent raw claimとしてscoped transferしてよい。

source / destinationがoverlap/touchし、contiguous union全体が同じrooted ownerのvacant responsibilityでcoverされる場合は:

```text
union rangeのresponsibilityを一つのtemporary raw claimとしてtransfer
same scoped raw claimをsrc/dstに使用
```

してよい。

source / destinationがdisjointであり、それぞれのrangeのresponsibilityをownerが保持する場合は:

```text
two disjoint temporary raw claims
```

としてtransferしてよい。
二つのselection間のgapがrawである必要はない。

operation終了時、post-state raw responsibilityはexactly once同じorigin ownerへ返すか、
relocation transitionが定義する別の明示的consumerへtransferする。
metadata updateだけへresponsibilityを「戻した」とみなしてはならない。

このためだけに:

```text
RawRange
RawSlice
RawSpan
persistent substorage
(ptr<byte>, len) capability
```

等を導入しない。

---

# 25. arrays / span

**Provisional**

Draft 10以降ではnative arrayとcontiguous range accessを、
C pointer arithmetic / one-past modelから独立に定義する。

中心原則は:

```text
ref<mode,T>
    = one live T への scope-bound access capability

span<mode,T>
    = contiguous 0..N live T への scope-bound access capability
```

である。

`span` はowner / container / allocation handleではない。

## 25.1 native Array<T,N>

`Array<T,N>` はcompile-time element count `N: usize` を持つfixed-size aggregate typeである。

`N == 0` を許す。

最低限:

- elementsはindex orderを持つ
- elementsはcontiguous
- adjacent element start間のstrideは `sizeof(T)`
- element `i` のvalid index conditionは `i < N`
- each elementはarray rootに従うfixed subobject
- elementは独立lifetime rootではない

とする。

`N == 0` のarrayはlive elementを一つも持たない。

§23.1の `sizeof(type) >= 1` はarray typeにも適用されるため、
`Array<T,0>` のobject representation自体が0 bytesであることは要求しない。

contiguityはelement subobject間のsemantic/layout relationであり、
zero-element arrayにdummy element objectを要求しない。

## 25.2 array element projection

live array refからのelement projectionはsafe typed derivationである。

conceptually:

```text
array_element(
    a: ref<mode, Array<T,N>>,
    i: usize
) -> ref<mode,T>
```

precondition:

```text
i < N
```

result refはparent array refにscope-dependentであり、
parentより長生きしてはならない。

array elementはfixed subobjectなので、このprojectionは独立lifetime root authorityを生成しない。

persistent array ptrからも、boundsを満たすfixed element location tokenをsafeにprojectionできる。

conceptually:

```text
array_element_ptr(
    p: ptr<Array<T,N>>,
    i: usize
) -> ptr<T>
```

precondition:

```text
i < N
```

parent ptrがdanglingでもprojection自体はtyped location derivationとして可能である。
result ptrはparentのBackingRegion / object-incarnation / projection provenanceを引き継ぎ、
新しいlifetime rootやdereference authorityを生成しない。

Draft17.42のCURRENT_SPEC選択時の具体source例外は§17.32.5に限る。本節の一般conceptual signaturesから任意のArray/ref/ptr sourceを自動的にadmitしない。

## 25.2a whole-value Array consuming decomposition

generic `Array<T,N>` valueを、source-visible partial-move stateを導入せずに
各element valueへwhole-value decompositionするoperationを持つ。

conceptually:

```text
consume_array<T,N>(
    array: Array<T,N>,
    consumer: block(T) -> unit
) -> unit
```

call siteのArray argumentは§4.7のordinary value-use ruleに従う。

従って:

```text
Copy(Array<T,N>) == true
    => argument valueをcopyし、caller bindingはAvailableのまま

Copy(Array<T,N>) == false
    => caller bindingをconsumeしてreceived Array valueをtransfer
```

とする。

`consume_array` 自体がCopy valueを強制moveするspecial ruleは持たない。

received Array valueについて:

```text
element 0
element 1
...
element N-1
```

をindex orderで、各一回だけfresh callable parameterへtransferする。

normal completion後、received Array valueは残らない。

source programは途中の:

```text
[Consumed, Consumed, Available, ...]
```

のようなpartially-moved Array stateを観測できない。

`N == 0` ではconsumer invocationは0回であり、
received zero-element Array value自体はこのexplicit consuming operationにより処理される。

consumerはexisting nonescaping callable ruleに従う。
concrete `N == 1` 等を理由にouter captured non-Copy bindingを恒久consumeできる
special cardinality ruleは追加しない。

v0ではrecoverable mid-decomposition failure protocolを導入しない。
`consumer: block(T)->unit` のnormal completion structureを用いる。

## 25.3 span type

v0は:

```text
span<read,T>
span<write,T>
```

をscope-bound contiguous access capabilityとして持つ。

ordinary spanのpropertyは:

- Copy
- Discardable
- nonescaping
- hidden scope identityを持つ
- hidden scope / semantic dependencyを持ち得る

である。

`Copy(span<...,T>)` / `Discardable(span<...,T>)` は `T` のpropertyに依存しない。
spanはcovered valuesをownしないためである。

`span<write,T>` はmutation authorityでありexclusive authorityではない。
複数のwrite spansがoverlapしていてもよい。

spanはlifetime-ending authorityを持たず、covered elementを`take` / `destroy`する権限を生成しない。
`exclusive span`はv0 coreに導入しない。

従ってwrite spanだけからLLVM `noalias` 等を導いてはならない。

## 25.4 span abstract semantics

`S: span<mode,T>` と `len(S) == n` がliveなら、
Sは **0個以上のcurrent live `T` object locations** の
contiguous sequenceへのcurrent access capabilityを表す。

`n > 0` の場合、そのsequenceは一つのlive BackingRegion内にあり、
covered elementsをconceptually:

```text
E[0], E[1], ... E[n-1]
```

とし、少なくとも:

- 各 `E[i]` はcurrent live `T` object/subobject
- index orderとmemory orderが一致する
- adjacent element start間のstrideは `sizeof(T)`
- all covered element byte ranges are inside the same live BackingRegion
- modeに応じたread/write accessがbody scope中成立する
- covered element locations / required root lifetimesがspan scope中失効しない

ことを要求する。

`n == 0` の場合、live `T` objectもbacking byte rangeも一つもcoverしない。
そのためabstract semantics上:

- first-element ptr
- one-past ptr
- null ptr
- dummy T object
- BackingRegion identity
- zero-byte / dummy backing allocation

を要求しない。

zero-length spanがnon-empty parentからderiveされた場合、implementationがparent BackingRegion informationを
内部表現として保持してもよいが、それはzero-length span validityのsemantic requirementではない。

implementationはspanをmachine address + length等へloweringしてよいが、
そのrepresentationはsource semanticsではない。

## 25.5 span does not freeze values

spanのlivenessは、covered elementsの **current semantic valueが不変であること** を意味しない。

aliasing `ref<write,T>` / `span<write,T>` 等から、
covered elementを`replace` / `store`してよい。

span自身が要求するのは主に:

- covered T object/subobject incarnationの継続
- location / backing stability
- access authorityの継続

である。

span自身はcovered elementのcurrent-value identityへblocking semantic dependencyを自動追加しない。

例えば `span<read,Option<T>>` からelement refを取り、
さらに`Some` payload refを取得した場合、
payload refだけがそのspecific conditional occurrenceへのdependencyを追加する。

従ってwhole-array/element replaceでfixed element incarnationが維持されるならspan自体は残り得るが、
old payload occurrenceへ依存するcapabilityは通常の`Reset` conflict ruleに従う。

## 25.6 len / element

```text
len(s: span<mode,T>) -> usize
```

はsafe total operationである。

index projection:

```text
element(
    s: span<mode,T>,
    i: usize
) -> ref<mode,T>
```

はprecondition:

```text
i < len(s)
```

を持つ。

result refはspanのscope dependencyとsemantic dependencyを継承し、
spanより長生きしてはならない。

`element` はrange capabilityからpoint capabilityへのtyped projectionであり、
pointer arithmeticをsource semanticsとして導入しない。

## 25.7 subspan

conceptual operation:

```text
subspan(
    s: span<mode,T>,
    start: usize,
    count: usize
) -> span<mode,T>
```

はprecondition:

```text
start <= len(s)
count <= len(s) - start
```

を持つ。

`start + count <= len(s)` ではなく上記形を基本にすることで、
precondition evaluation自体のunsigned overflowを避ける。

result spanはparent spanのscope / semantic dependencyを継承する。

parent spanはconsumeされない。
従ってparentとsubspan、または互いにoverlapする複数subspanを同時に保持してよい。

特に:

```text
subspan(s, len(s), 0)
```

はvalid zero-length spanである。

v0はdisjoint split専用primitiveをcore requirementとしない。
必要なら二つの`subspan`を作れる。
write spanでもoverlap自体はillegalではない。

## 25.8 read/write authority reduction

```text
span<write,T> -> span<read,T>
```

はsafe total authority reductionとする。

reverse conversionは提供しない。

この関係はordinary `ref<write,T> -> ref<read,T>` と同じである。

§11.4と同様に、already-selected contextが`span<read,T>`を要求する場合、
`span<write,T>`をbuilt-in contextual weakeningで使用してよい。
candidate lookup / overload rankingのgeneral implicit conversionにはしない。

## 25.9 Array -> span

live native array refから全element spanをsafeに導出できる。

conceptually:

```text
array_span(
    a: ref<mode, Array<T,N>>
) -> span<mode,T>
```

result lengthは `N`。

result spanはarray refにscope-dependentであり、
array refが持つsemantic dependencyも継承する。

`Array<T,0>` からはvalid zero-length spanを得る。

Cのarray-to-pointer decayに相当するimplicit conversionは導入しない。
Array -> spanはtyped semantic operationとして明示する。

## 25.10 dynamic container / custom backing bridge

language coreはVec / Ring / Arena等のmetadataやcapacity policyを理解しない。

statically-known fixed array projection以外からspanを作るlibraryは、
localized privileged / `unchecked` boundaryを使用してよい。
ただしmetadataはcovered elementsのlivenessを記述するevidenceであってaccess/lifetime authorityのoriginではない。
non-empty span loanは、container/rooted regionが既に保持するlive-object responsibilityとstability authorityからderiveしなければならない。
zero-length spanはcovered object / backing rangeを持たないため、proven length 0を表すためだけにdummy BackingRegionや
lifetime authorityを新しく用意する必要はない。

conceptually:

```text
unchecked loan_span<mode,T>(container-specific evidence...) { |s|
    ...
}
```

のようなprimitiveを想定するが、surface syntaxは§13.8のloan syntaxと合わせてOpenとする。

loan bodyはspan scopeを越えてcapabilityを持ち出せない。

少なくともbody entryからexitまで:

- `len > 0` ならcovered rangeが同一live BackingRegion内にある
- element layout / alignment / strideが`T`と一致する
- `len`個すべてのcovered objectがcurrent live `T`
- covered element locationsが変わらない
- covered lifetime-root incarnationsが終了しない
- requested modeに必要なaccessが成立する
- source metadataとactual occupancy/livenessが一致する

ことをpreconditionとする。

falseならNewLang UBである。

v0でindependently managed container elementsをsafeにloanする代表方式は、
covered rootsを一つのcommon/coarse `LifetimeDomain`でstabilizeすることである。

```text
ordinary ref<read, LifetimeDomain D> live
    => exclusive D unavailable
    => covered roots cannot be lifetime-ended
```

という既存mechanismを再利用する。

coarse domainのためspan外のunrelated element lifetime-ending operationまで禁止されることをv0では許容する。
range-local lifetime authority / dynamically-many independent domainsの精密なloanはv0 coreに追加しない。

## 25.11 scope / function boundary

spanはordinary refと同様にscope-bound / nonescapingである。

少なくとも:

- function parameterとして受け取れる
- nested function/callableへより短いscopeで渡せる
- local aggregateに包む場合もdependencyを保持する
- persistent fieldへ保存できない
- globalへ保存できない
- escaping closureへcaptureできない
- dependency sourceより長いscopeへ持ち出せない
- ordinary function resultとしてreturnできない

とする。

従ってv0では:

```text
fn tail(s: span<read,T>) -> span<read,T>
```

のようなborrowed-result APIを一般には書けない。

必要なら:

- `(start, count)` 等のordinary valueを返し、caller側で`subspan`する
- caller-owned lexical block内でsubspanを作る
- nonescaping callback / loan bodyでderived spanを使用する

等を用いる。

`ResultScopeDeps = InputScopeDeps(...)` のようなinterprocedural borrowed-result lifetime polymorphismは、
spanだけのためには導入せずDeferredとする。

これはspan固有の問題ではなく、ordinary refをfunctionから返せないv0の既存境界と同じである。
## 25.12 effect summary / overlap precision

v0はspan導入のためにgeneral integer/range theorem proverを追加しない。

span parameterの`Referent(...)`は、そのspanがcoverするtyped interval全体を表すrelative range placeとして扱ってよい。

span経由でdynamic index elementを変更するcalleeは、
covered range全体に対するconservativeな:

```text
Change(Referent(Param(i)))
Reset(Referent(Param(i)))   // covered Tがconditional descendantを持ち得る場合
```

相当へsummaryをwidenしてよい。

ここでspan referentに対する`Change` / `Reset`は、
covered elementsへpointwise / may-effectとして適用されるものと解釈する。

異なるspan actualsについては、compilerがderivationからdisjointと証明できない限りmay-overlapとしてよい。

v0 semanticsは以下を要求しない。

- symbolic integer inequality solving
- general interval algebra
- Presburger arithmetic
- `i != j` からのgeneral element disjointness proof
- arbitrary dynamic subrange separation proof

constant indexやcommon-parent subspanの明白なdisjointnessをimplementationが追加精密化してよいが、
それはv0 source semanticsの必須能力ではない。

## 25.13 persistent range token はDeferred

v0 coreはfirst-class persistent:

```text
(ptr<T>, len)
range<T>
```

等を定義しない。

理由は、persistent rangeに:

- empty-range anchor
- object incarnation relation
- backing reuse後のstaleness
- independently-live elementsのidentity
- reacquisition semantics

という追加問題が発生する一方、v0での必須use caseがまだ確認できていないためである。

persistent subrange stateが必要なlibraryは、まずcontainer/owner固有の:

```text
owner identity / handle
start
count
```

等を保持し、利用時にscoped spanを再取得する設計を検討する。

persistent range tokenは実コードで繰り返し必要性が確認された場合に再検討する。

## 25.14 raw bytesとの分離

spanは **live typed objectsへのaccess capability** であり、raw occupancy claimではない。

従って:

- `Storage` の代替ではない
- uninitialized bytesをtyped spanとして安全に見る機構ではない
- §24のraw byte copy authorityを表さない
- §24のopaque lifetime-root relocationを表さない

raw `Storage` / overlap-safe raw byte copy / typed semantic move /
live `byte` span / opaque root relocationは区別する。

backendがtyped operationを`memcpy`等へ最適化することはsource semanticsとは別問題である。

## 25.15 C compatibilityとは独立

native span semanticsはCの:

- pointer arithmetic
- one-past pointer
- array decay
- begin/end pointer idiom

を再現するためのものではない。

C frontendは必要なら§31のunchecked compatibility primitiveへloweringする。
C compatibilityを理由にnative spanへpersistent pointer-range semanticsを追加しない。

---

# 26. sum type / Option / Result / match

**Provisional**

v0 のsum typeは **nominal / closed / payload-carrying value type** とする。

sum typeをC `switch`用tagged unionの特殊機構としてではなく、

> valueをvariantごとのexactly-once lexical blockへdispatchする value-producing control construct

として扱う。

## 26.1 declaration model

general sum declaration source syntaxは引き続き **Provisional** とする。

conceptual declaration shape:

```text
sum Option<T> {
    None,
    Some(T),
}

sum Result<T, E> {
    Ok(T),
    Err(E),
}
```

v0 の各variantはsemanticに:

```text
Variant
Variant(T)
```

のいずれかとする。

一variantが複数fieldを直接持つmodelはv0に入れない。必要ならaggregateをpayload valueにする。

variant名はdefining sum type内で一意でなければならない。

M9.1 / Draft 17.10 は**general declaration grammarを固定しない**。
ただしsemantic contextで既知のclosed nominal sumに対する§26.3 constructorと§26.9–26.10 match/pattern source profileは、
本節のconceptual declaration spellingから独立してexact closed source formとして固定する。

## 26.2 Option / Result

`Option<T>` / `Result<T,E>` は一般sum mechanism上のpredefined nominal typesとする。

```text
Option<T>:
    None
    Some(T)

Result<T,E>:
    Ok(T)
    Err(E)
```

特別なownership / lifetime semanticsは持たない。

Draft 17.21の§16.3 bounded recursive aggregate profileでは、
general generic type frontendを開かず、exact `Option<ptr<H>>` formだけを
そのpredefined Option mechanismのconcrete instantiationとしてsource-admitする。
このinstantiationにspecialなoptional-pointer/nullability semanticsは無く、
本節以下のordinary sum semanticsをそのまま使う。

## 26.3 construction

constructorはnominal value constructionでありordinary function lookup / associated-function lookup / member lookupには参加しない。

Draft 17.10で、semantic contextで既知のclosed nominal sumに対するconstructorのexact closed source formを次に固定する。

```text
payloadless_constructor :=
    sum_type '::' variant_name

payload_constructor :=
    sum_type '::' variant_name '(' expression ')'
```

ここで:

- `sum_type` は、surrounding type source syntaxで既に表現可能であり、semantic analysisで具体的なclosed nominal sum typeへ解決されるtype form。
- `variant_name` は一つのvariant identifier。
- `::` は隣接した二つの`:`からなるcontextual two-character punctuation。
  `: :`は同じ`::`ではない。
  `(`、`)` も上記productionのliteral punctuation。
- `::`のここでのsource admissionは既知のconcrete closed nominal sum constructorだけ。
  general module/type qualification grammarやfree-function qualified callsは追加しない。
- payload constructorのargumentはexactly one ordinary expressionであり、trailing commaはこのclosed formでは持たない。

代表例:

```text
Option<u32>::None
Option<u32>::Some(u32(42))

Result<u32, Error>::Ok(u32(42))
Result<u32, Error>::Err(error)
```

constructor candidateはqualified `sum_type::variant_name` として解決し、unqualified variant inferenceを行わない。

resolution / applicability:

1. `sum_type` をtypeとして解決し、closed nominal sumであることを要求する。
2. `variant_name` はそのsum type自身のvariant setだけから解決する。
3. unknown variant、別sumにだけ存在するvariant、payload arity mismatchはconstructor semantic error。
4. payloadless variantのvalid source formはparentheses無し、payload variantのvalid source formはexactly one expressionを持つparentheses付きform。
5. payload expressionには通常のleft-to-right evaluation / value-use ruleを適用する。
6. successful constructor expressionのstatic result typeはexactly resolved `sum_type`。

constructor-like spellingのresolution failureをordinary function / associated-function / member lookupへfallbackしてはならない。
同名variantを持つ別sum typeが存在しても、explicit `sum_type` qualificationによりcandidate setは混ざらない。

このsource profileはgeneral generic inference、specialization、constructor overload ranking、ADL的lookupを追加しない。

## 26.4 Copy / Discardable

sum typeのpropertyは全possible payload typeからstaticに導出する。

payloadなしvariantは各propertyについて`true`を寄与する。

conceptually:

```text
Copy(Sum)
    = all possible payload types are Copy

Discardable(Sum)
    = all possible payload types are Discardable
```

runtime current variantによってpropertyを変えない。

## 26.5 representation

sum representationはopaque。

semanticに保証するのは:

- current variant identity
- active variantがpayloadを持つ場合、そのcurrent payload semantic value

のみ。

保証しないもの:

- discriminant size
- discriminant integer value
- variant declaration orderとrepresentationの対応
- payload offset
- explicit tag byteの存在
- niche optimizationの有無
- cross-compiler / cross-version ABI stability

v0 coreではraw discriminant integerを取得するprimitiveを提供しない。

variant observationは`match`を用いる。

## 26.6 sum root と conditional payload occurrence

live sum objectは通常のlifetime-root incarnationを持ち得る。

payload付きvariantがactiveな間、payloadはenclosing sum rootに従う **conditional subobject occurrence** を持つ。

例:

```text
Option<T> root S
current variant = Some
payload occurrence = P
```

payload occurrence `P` はlifetime rootではない。

従ってpayload ptrを得ても:

```text
take(payload_ptr, ...)
destroy(payload_ptr, ...)
```

によってpayloadだけをindependently lifetime-endしてはならない。

payload occurrence lifetimeはenclosing sum state transitionに従う。

## 26.7 whole-sum replace / store

whole-sum `replace` はenclosing sum root incarnationを維持する。

ただしconditional payload occurrenceは作り直す。

```text
before:
    sum root S
    old active payload occurrence P_old, if any

whole replace

after:
    sum root S                    // preserved
    old P_old                     // ended
    new active payload P_new      // fresh, if any
```

これはold/new variantが同一でも同じ。

```text
Some(old) -> Some(new)
```

でも`P_old`終了 + fresh `P_new`開始とする。

variant equalityによる特例を作らない。

targetに存在したold payload semantic valueはreturned old sum valueへtransferされる。target側のold payload occurrence identity自体はtransferしない。

`store` は従来どおり`replace + discard old`であり、sum type自体が`Discardable`であることを要求する。

## 26.8 payload-only replace

live payload refに対する:

```text
replace(payload_ref, new_payload)
```

はordinary same-place replaceである。

```text
payload occurrence P:
    preserved

payload current semantic value:
    old -> new
```

従ってpayload occurrence `P` にsemantic-dependentなcapabilityがliveでも、このoperationが`P`をpreserveするとcompiler-knownなら許可できる。

## 26.9 match

`match` はvalue-producing expression。

source word `match` は§21.8のcurrent structural reserved setに属し、
ordinary function / parameter / local等のordinary lexical nameとして導入できない。
従ってexpression positionの `match` は本closed match expressionのstructural introducerであり、
同spellingのordinary free-function call `match(...)` へfallbackするsource routeは持たない。
field / variant / member labelとしての `match` まで本ruleだけで一律に予約しない。

Draft 17.10でexact closed source formを次に固定する。

```text
match_expression :=
    'match' expression '{'
        [ match_arm (',' match_arm)* [','] ]
    '}'

match_arm :=
    sum_pattern '=>' lexical_block
```

`lexical_block` は§19.1の既存 `{ ... }` blockであり、arm bodyをbare expressionにはしない。

`=>` はmatch-arm contextで用いる**隣接した二文字punctuator**とする。
lexicallyは `=` tokenの直後に空白なしで `>` tokenが続く形であり、`= >` はarm separatorではない。

arm間のseparatorは `,` である。

- newline / CRLFは従来どおりwhitespaceであり、arm separator / terminatorではない。
- 最終armのtrailing commaは許可する。
- comma無しで二つのarmを並べてはならない。
- empty arm list `match expression { }` はsyntaxとして許可する。
  そのmatchがsemanticにvalidかは§26.11のexhaustivenessで判定し、少なくともvariantを持つclosed sumではmissing-arm errorになる。
  本ruleはzero-variant sum declarationを新たに導入・保証するものではない。

例:

```text
let y =
    match x {
        Some(v) => {
            transform(v)
        },
        None => {
            default_value()
        },
    }
```

scrutinee expressionは一度だけ評価する。

current variantに対応するarmだけを選択し、そのarm bodyをexactly once評価する。
各arm bodyは通常のblock result / availability / terminator ruleに従う。
fallthroughはない。

match modeを選ぶsource keywordは追加しない。
§26.12 / §26.14どおりscrutineeのstatic typeがordinary sum valueならconsuming match、
`ref<read,Sum>` / `ref<write,Sum>`ならborrowed matchとする。
direct `ptr<Sum>` やその他の型を暗黙borrow / derefしてmatch対象へ変換しない。

## 26.10 v0 pattern

Draft 17.10でexact closed pattern formsを次に固定する。

```text
sum_pattern :=
      variant_name
    | variant_name '(' binding_name ')'
    | variant_name '(' '_' ')'
```

意味:

- `Variant`: payloadless variantだけに適用できる。
- `Variant(binding)`: unary payload variantに適用し、payloadをfresh arm bindingへ渡す。
- `Variant(_)`: unary payload variantに適用し、payload binding/capabilityを作らない。
- payload arityとpattern shapeが一致しなければsemantic pattern error。

pattern中の`variant_name`はscrutineeの**static nominal sum type自身のvariant set**だけに対して解決する。
ordinary function lookup / associated lookup / constructor lookup /他sumのvariant setへfallbackしない。
unknown variantやscrutineeとは別sumにだけ存在するvariantはsemantic pattern-resolution error。

`binding_name` はfresh ordinary binding nameであり、selected armのlexical blockへ入る直前に成立し、
そのarm body内だけでscopeを持つ。
§4.9および§21.8のordinary-name admissibility ruleにより、payload binding nameとして
exact spelling `unit` / `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` は使用できない。
このrestrictionはpayloadのfresh ordinary bindingに適用するもので、variant label自体を同じsetで一律予約しない。
他arm、scrutinee expression、match後のcommon continuationへそのbinding自体を漏らさない。

exact spelling `_` はこのclosed profileでは `Variant(_)` のpayload-discard markerとしてだけ特別扱いする。
standalone `_` armはgeneral wildcard patternではなく、このgrammarに含まれない。
general sum declaration syntaxが未固定なので、`_` をvariant declaration名として扱うpolicyも本節では固定しない。

例:

```text
None
Some(v)
Some(_)
Ok(value)
Err(error)
```

v0では以下を入れない。

- general wildcard arm `_`
- match guard
- OR pattern
- nested pattern
- literal / range pattern
- implicit ref / mut pattern mode
- arbitrary aggregate destructuring in pattern
- qualified variant pattern

payloadがaggregateならarm body内で既存のwhole-value destructuringを使う。

## 26.11 exhaustiveness

`match` はexhaustiveでなければならない。

closed nominal sumのすべてのvariantについて、各variantをexactly one armでcoverする。

- missing variant: semantic compile error
- duplicate variant arm: semantic compile error
- unknown / wrong-sum variant: semantic pattern-resolution error
- pattern payload arity mismatch: semantic pattern error
- whole-match wildcard arm: v0 source grammarには存在しない

従ってempty arm list自体は§26.9のclosed grammar上parse可能だが、
variantを一つ以上持つsumでは通常のmissing-variant semantic errorになる。
duplicate/missing/wrong-sumをsyntax errorへ変換してpattern/exhaustiveness semanticsを隠してはならない。

## 26.12 consuming match

sourceに`move` / `consume` match mode keywordは追加しない。
scrutineeのstatic typeがordinary sum valueなら通常のvalue-use ruleを適用する。

`x` がCopyならsum valueをcopyしてmatchし、original bindingはAvailableのまま。

`x` がnon-Copyならwhole sum valueをconsumeする。

payload付きactive variantでは、active payload semantic valueをfresh arm bindingへtransferする。

ordinary bindingをpartially-moved stateにはしない。

## 26.13 consuming `Variant(_)`

by-value consuming matchで`Variant(_)`を選択した場合、active payload semantic valueをdiscardする。

従ってそのpayload typeはstaticに:

```text
Discardable(payload_type) == true
```

でなければならない。

## 26.14 borrowed match

sourceに`borrow` / `ref` match mode keywordは追加しない。
scrutineeのstatic typeがordinary `ref<read,Sum>` / `ref<write,Sum>` ならborrowed matchとする。

`r: ref<read, Option<T>>` に対する `Some(v)` では:

```text
v: ref<read,T>
```

を生成する。

`r: ref<write, Option<T>>` なら:

```text
v: ref<write,T>
```

を生成する。

これはgeneral implicit borrow/derefではない。programmerが既にref valueをscrutineeとして明示的に与えており、`match` がそのsum refをvariant-select / payload-projectするoperationである。

direct `ptr<Sum>` matchはv0に提供しない。必要ならまずsafe refを生成する。

## 26.15 borrowed `Variant(_)`

borrowed matchで`Variant(_)`を使う場合、payload ref/capabilityを生成しない。

従ってpayload occurrence dependencyも生成しない。

payload valueをconsume/discardしないため、payload typeの`Discardable` propertyも要求しない。

## 26.16 payload ref dependency

borrowed matchで生成されたpayload refは:

```text
payload_ref
    scope-depends-on parent sum ref
    occurrence-depends-on current payload occurrence P
```

とする。

dependencyはarm lexical scopeに限定されない。

payload refをmatch expression result等として外へ渡せる場合、通常のscope dependencyを満たす限り、そのderived capabilityはpayload occurrence dependencyを保持したままarm後もliveでよい。

## 26.17 payload ref と state transition

payload occurrence `P` にdependentなcapabilityがliveな間:

```text
replace(parent_sum_ref, ...)
store(parent_sum_ref, ...)
```

等、`P`を終了し得るoperationは禁止する。

一方:

```text
replace(payload_ref, new_payload)
store(payload_ref, new_payload)
```

が`P`をpreserveするなら通常のproperty ruleの範囲で許可できる。

same parent placeへaliasする別write refを通じたtransitionも、`P`をinvalidateし得るなら同じくconflictする。

compilerがalias/disjointnessまたはpreservationを証明できなければconservativeにconflictとする。

## 26.18 function call 越しのdependency

payload occurrence dependencyを含むsemantic dependencyのcall-boundary ruleは§13.5bに従う。

dependency-bearing payload refをparameterへ渡せばcallee parameterはdependencyを継承する。

potentially overlapping broad write refをcalleeへ渡す場合も、
calleeのcompiler-generated semantic invalidation summaryから
payload occurrence preservationを証明できる場合はcall可能。

preservationを証明できない場合はconservativeにrejectする。

従って:

```text
update_payload(payload_write_ref)
```

はpayload occurrenceをpreserveするsummaryなら許可できる。

一方:

```text
reset_parent(parent_write_ref)
```

がconditional payload occurrenceをinvalidateし得るsummaryなら、
該当payload capabilityがliveでalias可能な場合は拒否する。

sum type専用のgeneral effect systemは導入しない。

## 26.19 payload ptr

live payload refからpersistent `ptr<T>` をderiveしてよい。

そのptrはcurrent payload occurrence `P`を指すsemantic provenanceを保持し得る。

ただしptr value自体は`P`を維持するblocking semantic dependencyを持たない。

従ってwhole-sum transitionで`P`を終了してよい。
transition後もptr value自体は残ってよいがdanglingになる。

同じphysical addressで後にfresh payload occurrence `P2`が開始しても、stale ptrは`P2`へ復活しない。

## 26.20 payload ptr から ref

conditional payload由来`ptr<T>`からsafe refを再生成する場合、通常のptr->ref preconditionに加えて:

- originating/enclosing sum rootがlive
- ptrが指すpayload occurrence `P`が現在live
- current active conditional subobjectが **同じ `P`**
- 生成refへ`P` occurrence dependencyを付与できる

ことを要求する。

compilerがこれを証明できない場合はsafe ref生成不可。

localized `unchecked` boundaryを用いる場合でも、実際に同じlive occurrenceであることがpreconditionとなる。

## 26.21 parent refs across transition

payload-dependent capabilityが存在しない限り、ordinary parent refsはwhole-sum transitionを越えてliveでよい。

parent root incarnationは維持されるため、read refはtransition後のcurrent variant/valueを観測できる。

```text
parent refs:
    stable across whole-sum value transition

payload refs:
    stable only while their payload occurrence survives
```

## 26.22 payloadless arm と later mutation

`match` arm selectionはscrutinee evaluation時に一度決まる。

payload-dependent capabilityを生成していないarmで、後からaliasing writeによりparent sum variantを変更しても、既に選択されたarmが途中で切り替わることはない。

match selection自体はparent stateをarm終了までfreezeしない。

## 26.23 match-derived variant fact

compilerはselected arm内で`current variant was X at match selection`等のfactを使用できる。

ただしmemory-backed parent valueのcurrent variantに関するfactは、関連mutation / unknown call / alias effectでconservativeにinvalidateする。

payload occurrence capabilityがliveなら、そのoccurrence existenceはfactではなくsemantic dependencyにより保護される。

## 26.24 match result

normal completionするarmsのresult typeはexactly同一でなければならない。

implicit conversion / overload rankingは行わない。

`return`, `break`, `continue`等でterminatesするarmはcurrent normal match-result joinに参加しない。

このruleは`if`と共通。

## 26.25 outer availability join

normal completionする各armからcommon continuationへjoinする場合、outer non-Copy binding availability stateは全normal incoming edgeで一致しなければならない。

sum type専用のownership join stateは導入しない。

## 26.26 non-Discardable payload

consuming `Variant(binding)` はactive payload valueをfresh bindingへtransferするため、non-Discardable payloadでも成立する。

以後、そのarm bindingに通常のnon-Discardable ruleを適用する。

## 26.27 nested sum

nested borrowed matchはsemantic dependencyをtransitively合成する。

outer payload occurrenceとinner payload occurrenceの両方に依存するderived payload capabilityを作れる。

outer variant transitionもinner variant transitionも、該当occurrenceをinvalidateするならdependent capabilityがliveな間は禁止される。

## 26.28 same payload type in different variants

同じpayload typeを持つ別variantでもoccurrence identityはvariant occurrenceごとに別。

same physical locationでもold occurrence終了 + fresh occurrence開始とする。

whole-sum same-variant replaceでも同様。

## 26.29 generic sum

generic payload `T`について通常のgeneric ruleを適用する。

`T`をCopy / Discardableと仮定しないため、`Option<T>` / `Result<T,E>`もそのpropertyを仮定せずdefinition-timeにcheckする。

## 26.30 Result early return

v0では`?`等の専用propagation syntaxを導入しない。

明示的に:

```text
let value =
    match parse(input) {
        Ok(v) => {
            v
        },
        Err(e) => {
            return Result<Output, Error>::Err(e);
        },
    }
```

と書く。

`Err` armはterminatorなのでnormal match-result joinに参加しない。

## 26.31 Option early return

同様に:

```text
let value =
    match option {
        Some(v) => {
            v
        },
        None => {
            return Option<Output>::None;
        },
    }
```

と書ける。

将来propagation sugarを追加する場合も、本節の明示的`match` semanticsへのsyntax sugarとして定義できる。

## 26.32 v0 non-goals

v0 sum/match coreには少なくとも以下を含めない。

- `if let`
- `while let`
- `?`
- match guards
- OR patterns
- nested patterns
- literal / range patterns
- whole wildcard arm
- implicit borrow/deref matching
- ordinary binding partial move
- payload-specific lifetime-root take/destroy
- user-visible variant-stability token
- exclusive variant-transition authority
- runtime borrow flag
- runtime variant-dependent Copy/Discardable property

必要性はreal code / diagnostics / compiler complexityを観測してから判断する。

---

# 27. bindings / value-oriented control flow / availability analysis

**Provisional**

Draft 9 では ordinary binding の definite-initialization subsystem を可能な限り削り、
single-assignment + value flow + non-Copy availability analysis で置き換える。

## 27.1 ordinary binding

ordinary local binding は:

```text
let x = expression
```

の形で生成し、必ず initializer を持つ。

source word `let` は§21.8のcurrent structural reserved setに属し、
ordinary lexical nameとして導入できない。
block-item positionではclosed binding formのstructural introducerとして扱い、
ordinary function/local name `let` とのsource ambiguityを作らない。

binding nameはordinary lexical nameであり、§4.9のdistinguished core spelling `unit` および
§21.8のcurrent structural reserved set `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` を使用できない。
従って:

```text
let unit = expression
```

はbinding-name admissibility errorであり、`unit` をshadowするlocal bindingを生成しない。

v0 では以下を持たない。

- initializer のない ordinary local
- ordinary binding への再代入
- ordinary binding の再初期化
- `var` / `mut` のような mutable-binding mode

binding immutability は object immutability を意味しない。

memory mutation は `ref<write>` / Storage / container operation 等で行える。

## 27.1a multi-result binding

複数の独立したresult responsibilityを返すexpressionに対し、v0は専用のmulti-result bindingを持つ。

closed source form:

```text
multi_result_binding := 'let' '(' name ',' name (',' name)* ')' '=' expression
```

block itemとして使う場合は§19.1に従い末尾に `;` を付ける。

例:

```text
let (value, empty) = take(p, ending);
```

規則:

- receiver countは2以上。
- RHSはexactly once評価される。
- RHSのchecked result countはreceiver countとexactly一致しなければならない。
- resultはchecked result orderに従ってleft-to-rightにreceiverへ対応する。
- receiver名は互いにdistinctで、current lexical scopeに対するfresh binding名でなければならない。
- receiver名に§4.9のdistinguished core spelling `unit` または
  §21.8のcurrent structural reserved set `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` を使用してはならない。
- receiver bindingはRHS内ではscopeに入らない。
- RHS evaluation / semantic applicability / arity check / receivingの全てが成功した後に、全receiver bindingが一括してAvailableになる。
- failure時に一部receiverだけを成立させてはならない。
- produced result responsibilityからfresh bindingへのreceivingはownership transferであり、source bindingからのordinary Copy-useではない。
- receiverを省略するwildcard、nested receiver pattern、rest receiverはv0のこのformに含めない。

このsyntaxのparenthesesは**result receiver listのdelimiter**であり、tuple value / tuple type / general tuple destructuringを意味しない。
`take` の `T` と `slot<T>` は引き続き二つの独立したresult responsibilityであり、一つのtuple packageにはならない。

## 27.2 availability state

non-Copy ordinary binding について compiler が追跡する基本 availability state は:

```text
Available
Consumed
```

である。

binding の value-use は Available を要求し、non-Copy ならその後 Consumed になる。

Consumed binding を再び value-use してはならない。

Copy binding は value-use によって消費されない。

ordinary binding に `Uninitialized` / `MaybeInitialized` / `PartiallyMoved` state は設けない。

partial occupancy / initialization は `Storage` / `slot` と§15のrooted dynamic-region responsibility bridge側で扱う。
ordinary aggregate value construction自体にはpartially-live target aggregate state machineを設けない。
safe field-by-field in-place aggregate constructionは§16–17どおりDeferredである。

## 27.3 normal control-flow join

複数の normal control-flow edge が同じ continuation へ join する場合、
outer non-Copy binding の availability state はすべての normal incoming edge で一致しなければならない。

例:

```text
if (cond) {
    consume(x)
} else {
    unit
}

// one path: x = Consumed
// other:    x = Available
```

の後に共通 continuation を作ることはできない。

必要なら control-flow-dependent ownership を result value として再構成する。

control-flow terminator でその construct を離れる edge は、その construct の normal result / normal-state join には参加しない。

value resultがhidden semantic dependencyを持つ場合、
dependencyもvisible resultと同じincoming edgeでjoinする。

caller-visible / outer memoryのcurrent-value stateが各edgeで異なる場合も、
post-join current value/dependency stateは同じCFG relationでjoinする。

normative modelは§13.5aのhidden phi / block argument / memory-state phiである。
compilerはsoundなmay-set approximationを用いてよい。

## 27.4 if expression

`if` は value-producing expression である。

Draft 17.15でexact closed source formを次に固定する。

```text
if_expression :=
    'if' '(' expression ')' lexical_block 'else' lexical_block
```

ここで:

- `if` / `else` は§21.8のcurrent structural reserved setに属し、
  ordinary function / parameter / local等のordinary lexical nameとして導入できない。
- lexer-wide dedicated keyword token kindは要求しない。
- conditionを囲む `(` / `)` はこの `if` construct固有のdelimiterであり、
  general parenthesized/grouping expression syntaxを導入するものではない。
- condition parenthesesはoptionalではない。exact sourceでは必須。
- arm bodyはexactly §19.1の `lexical_block`。
- newline / CRLFは通常のtoken間whitespaceであり、branch separatorではない。
- `if_expression` 自体はtrailing semicolonを持たない。
  block itemとしてresultをdiscardする場合の `;` は§19.1のordinary expression-item ruleに従う。

condition expressionはexactly once評価し、static type `bool` を要求する。
condition resultに従ってexactly one lexical armを評価する。
未選択armをruntimeで評価しない。

### mandatory `else`

本closed value-producing profileでは `else` armをmandatoryとする。

```text
if (cond) {
    effect();
}
```

のようなno-`else` formは本grammarに含めない。

false pathへimplicit `unit` armを挿入せず、statement-only `if` categoryも追加しない。
effect-only conditionalが必要なら、例えば:

```text
if (cond) {
    effect();
} else {
}
```

のように両armをexplicit lexical blockとして書ける。
このexpressionをnon-tail block itemとして使う場合はwhole `if` expressionの後に§19.1どおり `;` を付ける。

### direct `else if`

direct:

```text
if (a) {
    x
} else if (b) {
    y
} else {
    z
}
```

は本closed grammarに含めない。
`else` の直後は必ずlexical blockである。

同じfinite branchingはnested `if`をelse-arm blockのtail expressionとして:

```text
if (a) {
    x
} else {
    if (b) {
        y
    } else {
        z
    }
}
```

と表現する。
future `else if` sugarを追加する可能性はDeferredであり、本revisionではsyntax identity / flattening ruleを固定しない。

### result / normal join

normal completionするarmsのresult typeはexactly同一でなければならない。
v0 はこの join のための implicit numeric conversion / overload ranking を行わない。

normal armのvisible result、hidden semantic dependency、outer availability、
caller-visible/current-value memory stateは§27.3の同じnormal CFG edge relationでjoinする。

Copy resultにimplicit extra copyを追加しない。
non-Copy arm resultは通常のvalue-use / transfer semanticsに従って `if` resultへ流れる。
arm-local scopeを越えてsurviveするresult / memory stateは既存scope/dependency compatibility ruleを満たさなければならない。

same static ref typeを持つnormal arm resultが異なるvalid dependency/provenance factを持つ場合も、
それだけを理由に `if` を禁止しない。
§27.3どおりsoundなjoined dependency/stateを保持し、証明不能な場合はcompilerがconservativeにwiden / precision-rejectしてよい。
特定production representationはsource semanticsではない。

### terminating arms

一方のarmが `return` 等でcurrent `if` normal continuationへ到達しない場合、
そのedgeはcurrent normal result type / availability / dependency / memory-state joinへ参加しない。
残るnormal edgeだけがnormal `if` result/post-stateを決める。

両armがterminatesしnormal outgoing edgeが0本の場合も、
bottom / never typeまたはsynthetic normal `unit` resultを導入しない。
このcaseのnormal result/type/state joinは存在しない。

### composition

nested `if`、§26の `match`、§19.1 / §27.9のexplicit `return` は、
各inner constructが生成するnormal / terminating edgeを外側の既存join ruleへそのまま合成する。

例えばinner `match` armが `return` すれば、そのedgeはinner matchのnormal joinにもouter `if`のnormal joinにも参加しない。
inner matchのnormal resultだけがその `if` armのlexical-block resultとしてouter joinへ参加する。

本profileは `if let` / pattern condition / match guard / ternary conditional / short-circuit boolean syntaxを追加しない。

## 27.5 loop expression

loop は loop-carried state を parameter values として明示する value-producing control construct である。

Draft 17.17でexact closed source formを次に固定する。

```text
loop_expression :=
    'loop' '(' [loop_parameter_list] ')' lexical_block

loop_parameter_list :=
    loop_parameter (',' loop_parameter)*

loop_parameter :=
    parameter_name '=' expression
```

ここで:

- `loop` は§21.8のcurrent structural reserved setに属し、ordinary function / parameter / local等のordinary lexical nameとして導入できない。
- lexer-wide dedicated keyword token kindは要求しない。
- parameter-list parenthesesはmandatoryであり、general grouping expressionを導入するものではない。
- zero parameter loopはexactly `loop () lexical_block`。
- parenthesisを省略した `loop lexical_block` / `loop { ... }` shorthandは本closed profileに含めない。
- loop parameter listのtrailing commaは許可しない。
- `parameter_name` はfresh ordinary lexical binding nameであり、同一loop parameter list内で互いにdistinctでなければならない。
- `parameter_name` には§4.9の `unit` または§21.8のcurrent structural reserved setを使用できない。
- admissibleなouter ordinary bindingと同じspellingを使う場合は、loop body内でそのouter nameを通常のinner lexical bindingとしてshadowする。

### parameter static type / initializer

loop parameterへsource-visible type annotationは本closed profileで追加しない。

各initializer expressionのnormal completionはexactly one valueを生成しなければならない。
そのvalueのstatic typeを対応するloop parameterのstatic typeとする。

initializer expressionsはleft-to-rightに評価する。
評価時のname lookupは**loop parameter導入前のouter pre-loop lexical environment**だけを使う。

従って:

```text
loop (a = outer_a, b = a) { ... }
```

で、new loop parameter `a` は `b` initializerのscopeには入らない。

- outer lexical `a` が存在するなら `b = a` はそのouter `a` をlookupする
- outer lexical `a` が存在しないならnew parameter `a`へresolveせず、ordinary unknown-name ruleに従う

initializerのleft-to-right evaluationにより、earlier initializerがouter stateをconsume / mutateした効果はlater initializerへ通常どおり反映される。
ただしearlier new loop parameter bindingがlater initializerへ見えることはない。

すべてのinitializer evaluation / receivingがnormalに成功した後、
first iterationのfresh loop parameter bindingsを一括して導入し、各initializer value responsibilityを対応するbindingへtransferする。

各later iterationではDraft 17.16どおりcontinue edgeからfresh bindingsを導入する。

loop bodyはexactly§19.1の `lexical_block` であり、そのiterationのloop parameter bindingsはbodyとordinary nested lexical descendantsでscopeを持つ。

`loop_expression` 自体はordinary expressionである。
non-tail block itemとして用いる場合は§19.1どおりwhole expressionの後に `;` を付け、tail expressionなら付けない。

代表例:

```text
loop (i = initial) {
    if (done(i)) {
        break i;
    } else {
        continue(next(i));
    }
}
```

zero-parameter example:

```text
loop () {
    continue();
}
```

### reference semantics / loop-header state

language reference semanticsは、initial argument packagesから始まり、
reachable continue edgeを有限回実行して到達し得るすべてのconcrete loop-header stateとexecution pathで定義する。

compilerはこれを直接unroll / enumerateする必要はない。
概念的なabstract loop-header state `H` を用いてよい。

`H` は少なくとも次の二層を持つとみなせる。

#### exact invariant layer

各reachable concrete edgeでexactに満たす:

- loop parameter count
- 各parameterのstatic type
- iterationごとのfresh binding identity
- ordinary Copy / non-Copy value-useとaffine responsibility conservation
- ending iteration-scopeとのscope/dependency compatibility
- loop entryからcaptureしたouter non-Copy bindingのavailability invariant

#### cyclic abstract layer

必要に応じてcyclicに近似してよい:

- parameter slotが現在carryするsemantic-package identity / possible origin
- carried valueのhidden dependency
- caller-visible / outer Copy/current-value facts
- current-value hidden dependency
- soundに保持できるfinite ref / dependency alternatives
- safetyに必要なcorrelation metadata

`H` はentryとbackedgeに対するinductive post-fixpointでなければならない。

abstract-state inclusionをconceptually `⊑` とすれば:

```text
EntryState ⊑ H

for each statically reachable continue edge i:
    ContinueTransfer_i(H) ⊑ H
```

または:

```text
Join(EntryState, ContinueTransfers(H)) ⊑ H
```

と表せる。

ここで `ContinueTransfer_i(H)` は、
`H`が表す任意のconcrete header stateからcurrent iteration bodyを通常のsource semanticsで実行し、
そのcontinue edgeへ到達した時のsuccessor stateをsoundly表すものとする。

reference semanticsは具体的reachable executionsであり、
specificationはcompilerへexact least fixed pointの計算を要求しない。
compilerは任意のsoundなinductive over-approximationを用いてよい。

### first iteration / later iterations

first iterationのfresh parameter bindingsはinitial argument packagesを受け取る。

later iterationのfresh parameter bindingsはreachable continue edgeがtransferしたpackagesを受け取る。

したがって:

- first iteration concrete stateだけをinputとしてbodyをcheckし、
  その結果をlater iterationへ無条件再利用するmodelは不十分
- 一回のsymbolic body analysisで済ませる場合、そのinput `H` 自体がentry + all reachable backedgesをsoundly subsumeしていなければならない

### symbolic affine package

fresh iteration binding identityと、bindingがownするdynamic semantic-package identityは別概念である。

non-Copy parameter slotについて、header abstractionはconceptually:

> current affine package carried by this loop-parameter slot

を表してよい。

各represented concrete header stateでは、そのslotにexactly one current affine responsibilityが存在しなければならない。

#### unchanged carry

current package `P` をconsume / transferしてcontinue argumentへ渡す場合、
next iterationのfresh bindingは同じdynamic package `P` のresponsibilityを受け取ってよい。

binding identityはfreshだがpackage responsibilityは一つだけsurviveする。

#### transformed carry

current package `P` をconsumeし、新しいsame-type package `Q` を生成してcontinueへ渡すことも、
通常のownership / dependency ruleを満たす限りlegalである。

この場合、next iterationのdynamic package identityを `P` と同一視してはならない。

header abstractionはunbounded concrete package-ID列を列挙する必要はないが:

- static type equalityからidentity equalityを推論しない
- possible originが複数でもaffine responsibilityをduplicateしない
- identity correlationを失って安全性を証明できない場合はprecision rejectしてよい

ものとする。

### static reachability basis

本節で `reachable continue / break / return edge` とは、
ordinary static control-flow semanticsで不可能と証明されていないedgeをいう。

host fixture / test harness / incidental runtime-known condition valueだけを理由にedgeを削除してはならない。

既存static semanticsがあるedgeへnormal controlが到達しないことを証明する場合はそのedgeを除外してよい。
本revisionはgeneral constant propagation / symbolic executionを要求しない。

### nested loop / body-sensitive call composition

nested loopは各自のheader state `H` を持つ。

- inner continueはinner headerだけへ戻る
- inner breakはinner loopのnormal result/post-stateとしてouter iterationへ戻る
- inner returnはenclosing function exitへ流れる
- outer continueはinner loopからnormalに戻ったpost-stateを通常どおりouter header transferへ用いる

nested fixed pointがimplementation上必要でも、それは新しいlanguage semantic categoryではない。
nested-loop production supportを本revisionは要求しない。

known acyclic body-sensitive callはcurrent iteration内の通常のstate transferとして扱う。
calleeのcaller-visible post-state / dependencyはcontinue / break / return edgeへそのまま流れる。
repeated executionはloop headerのcyclic abstractionが要約してよく、literal infinite inliningを要求しない。

recursive function SCC analysisは独立したprecision problemであり、本revisionでは解かない。

## 27.6 continue

Draft 17.17でexact source itemを次に固定する。

```text
continue_item :=
    'continue' '(' [continue_argument_list] ')' ';'

continue_argument_list :=
    expression (',' expression)*
```

ここで:

- `continue` は§21.8のcurrent structural reserved setに属し、ordinary lexical name / ordinary free-function calleeとして導入できない。
- parenthesesはmandatory。
- semicolonはmandatory。
- zero argumentはexactly `continue();`。
- argument listのtrailing commaは許可しない。
- `continue_item` はordinary expression / tail expressionではなく§19.1のdedicated terminating block item。
- active loop-control targetが無いcontextではsource-admissibility error。
- malformed `continue` structural syntaxをsame-spelling ordinary call/nameへfallbackしない。

continue edgeはcurrent iterationを終了し、各 argument expression の値をnearest active loopのnext iteration fresh parameter bindingsへ渡す。

source/semantic integration:

- argument countはtarget loop parameter countとexactly一致
- corresponding static typeはtarget loop parameter static typeとexactly一致
- argument expressionsはleft-to-right evaluation
- 各argument expressionのnormal completionはexactly one value
- value-useはCopy/consumeの通常規則に従う
- affine/non-Copy responsibilityをduplicate / loseしない
- argument valueのhidden dependencyもnext iteration parameterへ伝播する
- current iteration-local scopeに依存するsurviving value/current-value stateをedge越しに残さない

zero-parameter loopでは `continue();` がexactly arity 0として対応する。

continueはcurrent iteration lexical blockのnormal resultを持たない。

### captured outer non-Copy availability

loop entryからcaptureしたouter non-Copy bindingについて、
各statically reachable continue edgeのavailability stateはloop-entry stateとexactly一致しなければならない。

このruleはcyclic abstract wideningの対象にしない。
`Available / Consumed`をMaybe状態へ昇格させない。

iteration間で変化させたいaffine/non-Copy stateは、
通常loop parameter/packageとして明示的にcarryする。

break / return edgeにはこのcontinue-header invariantを適用しない。
それぞれ§27.7 / §27.9のexit ruleへ従う。

### multiple continue edges / dependency recurrence

複数のreachable continue edgeがある場合、
各edgeは上記exact obligationsを個別に満たしたうえで同じheader abstraction `H`へfeedする。

dependency / current-value / package-origin factsはliteral equalityを要求しない。
soundなjoin / finite alternatives / larger may-set / `Unknown` / wideningを用いてよい。

ただし:

- iteration-local dependencyをheaderへ持ち込まない
- possible safety dependencyをwideningでeraseしない
- one continue edgeのstateだけをcanonical next-header stateとして選ばない
- affine package identityをstatic typeだけで同一視しない
- lost correlationがunsafe acceptanceへつながる場合はconservative reject / analysis-precision rejectionへ倒す

ものとする。

## 27.7 break

Draft 17.17でexact source itemを次に固定する。

```text
break_item :=
    'break' expression ';'
```

ここで:

- `break` は§21.8のcurrent structural reserved setに属し、ordinary lexical name / ordinary free-function calleeとして導入できない。
- result expressionはmandatory。
- semicolonはmandatory。
- bare `break;` は本closed profileに含めない。
- unit resultを明示する場合は `break unit;` を用いる。
- `break_item` はordinary expression / tail expressionではなく§19.1のdedicated terminating block item。
- active loop-control targetが無いcontextではsource-admissibility error。
- `break(...)` をbreak専用call-like source formとして追加しない。
  current closed expression grammarはgeneral parenthesized/grouping expressionを持たないため、`break(expr);` をこのbreak grammarの別綴りとして扱わない。
- malformed `break` structural syntaxをsame-spelling ordinary call/nameへfallbackしない。

break result expressionはexactly once評価し、通常のvalue-useを適用する。

break edgeはnearest active loopを終了し、result valueをそのloop expressionのnormal resultとして外側へ渡す。

source/semantic integration:

- reachable break resultのstatic typeは既存§27.7 ruleどおりexactly一致
- break exitでouter non-Copy availabilityをjoinする場合は既存exact agreement ruleを適用
- ending loop/current-iteration scopeへのdependencyをsurviving result/current-value stateへ漏らさない
- breakはheader recurrenceへfeedしない
- conditional non-Copy break identityのlanguage legalityはDraft 17.16どおり維持し、production representation不足をsource restrictionにしない

breakはcurrent iteration blockのnormal resultを持たない。

### finite loop-exit join

header `H` がsoundに確立された後、
reachable break edgesはloopのfinite normal exit setとして扱う。

Copy result、ordinary ref/dependency result、outer Copy/current-value stateは
§27.3と同じfinite normal-join semanticsを用いる。

異なるbreak edgeがsoundな異なるnon-Copy dynamic package identityを結果としてtransferすること自体は
language-level illegalではない。
runtimeでは実行されたedge由来のexactly one responsibilityだけがsurviveする。

compilerがそのconditional affine identityをsoundに表現できない場合、
analysis-precision rejectionとしてよい。
一つのbreak edgeのidentityを選ぶ、fresh package identityを型だけからmintする、responsibilityをduplicateすることは不可。

break post-stateは、`H`からbody semanticsを通じてそのbreak edgeへ到達したstateであり、
entry stateへrestoreされる必要はない。

## 27.8 loop fall-through / zero normal exit

v0 prototype では loop body の normal fall-through を許可しない。

各statically reachable iteration path は最終的に:

- continue edge
- break edge
- return edge
- その他 current control construct を終了する明示的 terminator

のいずれかへ到達する。

implicit continue は存在しない。

Draft 17.17のsourceでは、normal fall-throughを避けるterminatorは§19.1のdedicated `continue_item` / `break_item` / `return_item`等として明示する。
nearest-loop targeting / nested-control-context inheritance / callable・loan boundaryは§19.1のloop-control source contextに従う。

### continue / break / return separation

edge classはsemantic上disjointである。

```text
continue -> current loop header recurrence
break    -> current loop normal exit
return   -> enclosing named-function exit
```

return edgeは:

- loop header recurrenceへ参加しない
- loop break result/state joinへ参加しない
- enclosing function exit semanticsへ流れる

return behaviorはsoundなheader `H`からiteration bodyを解析して得られるexitとして扱えばよく、
semantic modelがiteration回数だけreturn evidenceをunrollすることを要求しない。

### zero-break / no-normal-loop-exit

statically reachable break edgeが0本でも、それだけを理由にloopをstatic language errorにしない。

この場合:

- loop constructから外側へ戻るnormal outgoing edgeは0本
- normal loop result / normal post-state joinは存在しない
- bottom / never typeを導入しない
- synthetic normal `unit` resultを導入しない
- reachable return edgeは通常どおりenclosing function exitへ流れる
- remaining executionはcontinueを繰り返してdivergeし得る

これは「terminationをcompilerが証明した」という意味ではなく、
ordinary static control-flow graph上にnormal break exitが無いというsemantic outcomeである。

## 27.9 return

§19.1のreturn-enabled ordinary-function lexical contextにおけるexact source formは:

```text
return expr;
```

である。

`return expr` は enclosing named function を終了する terminator semanticsを表す。
source `return` はordinary expressionではなくdedicated terminating block itemであり、
semicolon無しtail formやbare `return;` は本closed profileに含めない。

`expr` はexactly once評価し、function result type と一致し、通常の value-use rule を適用する。

`return` edge は enclosing lexical block の normal result join に参加せず、
そのedge上では後続block item / tail expressionを評価しない。
match / if等のnormal joinでも同じterminating-edge exclusionを使う。

function-local scopesがreturn edgeで終了するため、
function result / caller-visible memory等、return後へsurviveするstateはending function-local scopeに依存していてはならない。

source ordinary-function declaration grammarは本節では定義しない。
function identity/signatureがhost registration等ですでにknownなordinary-function bodyにも同じsource ruleを適用できる。

## 27.10 ordinary partial move

ordinary aggregate binding の non-Copy partial move は許可しない。

whole-value destructuring / reconstruction を使う。

これにより ordinary non-Copy binding の state space を原則として `Available / Consumed` に限定する。

## 27.11 implementation model

このsource semanticsはSSA / block-argument style IRへloweringできる。

conceptually:

```text
loop_header(i, acc, hidden_state):
    ...
    branch loop_header(next_i, next_acc, next_hidden_state)

loop_exit(result, post_state):
    ...
```

のように、continue valuesとhidden current/dependency stateをsuccessor block argumentsとして表せる。

source-level mutable local / phi-assignment syntaxを導入する必要はない。

semantic dependencyも同じCFG/SSA edgeへghost metadataとしてloweringできる。

conceptually:

```text
visible:
    r = phi(r_a, r_b)

hidden:
    dep_r = phi(dep_a, dep_b)
```

とみなせる。

hidden dependency metadataはsource/runtime ABIへmaterializeする必要はない。

### cyclic analysis freedom

SSA/block-argument representation自体はloop safety proofではない。
compilerは§27.5のheader post-fixpoint obligationをsoundに満たさなければならない。

許されるimplementationには例えば:

- finite may-set
- monotone finite abstract domain
- `Unknown`
- widening
- memoized transfer
- worklist iteration
- inductive post-fixpoint証明
- safe correlation lossに対するconservative analysis-precision rejection

がある。

language specificationは:

- exact least-fixed-point iteration
- particular lattice representation
- particular widening operator
- fixed iteration count
- concrete ValueId enumeration
- source-visible loop invariant annotation

を要求しない。

widening / `Unknown`はreachable concrete stateのunder-approximationに使ってはならない。
可能なdependency / provenance / current-value blockerを消してunsafe operationをacceptしてはならない。

affine/non-Copy abstractionでは、possible identityがunknownでも
各concrete executionでexactly one responsibilityが存在することを保たなければならない。
その証明に必要なcorrelationをrepresentationできない場合はprecision rejectする。

first-iteration-only stateをlater iterationへそのまま再利用するoptimizationは、
すべてのreachable continue successorがそのstate/invariantへ戻ることを別途証明できる場合に限りsoundである。

---

# 28. compilation unit / nominal identity / future modules

## 28.1 v0 semantic compilation unit

**Fix**

v0 compilerは **one semantic compilation unit** を処理する。

implementationは一つまたは複数のphysical source fileを入力としてよい。

ただしphysical file boundaryはsemantic boundaryではない。

従ってsource fileは:

- namespaceを生成しない
- visibility boundaryを生成しない
- nominal identityを決めない
- associated lookup candidate setを決めない
- semantic effect ownershipを決めない
- separate compilation unitを意味しない

file path / input orderもlanguage semanticsへ使用しない。

source locationはdiagnostic / tooling metadataとして保持してよい。

## 28.2 single lexical namespace

**Provisional**

v0ではtop-level ordinary declarationsを一つのlexical namespaceで扱う。

ordinary declaration lookupはこのsingle compilation unit内で完結する。

異なるphysical source fileに分かれていても同じnamespaceに属する。

Draft 17.13の§18.1 ordinary non-generic function declarationについては、
同じsemantic compilation unit内のfunction name/signature visibilityをdeclaration textual orderから独立とする。
function bodyのordinary function name resolution / definition-time checkingより前に、
そのunitに属するbounded ordinary function signaturesがsemanticにavailableでなければならない。
これは全future declaration categoryへorder-independent visibilityを一般化するruleではなく、
§18.1で閉じたordinary function declaration categoryのexact ruleである。

Draft 17.21の§16.3 bounded recursive aggregate declarationについても、
そのclosed categoryに限ってnominal header collectionをfield resolution / value-body checkingより先に行い、
physical file / textual declaration orderから独立にする。
これは§16.3 exact profileのための追加ruleであり、general aggregate declaration ordering /
source-visible forward declaration / all nominal categoriesのorder-independent visibilityを意味しない。

Draft17.47 §16.4 adds whole-unit collection for its ordinary product declarations and relevant concrete instances. Product member resolution and completion precede ordinary signatures and body checking for that category. This does not change the existing collection rules for other declaration categories.

duplicate-name ruleの詳細は各declaration categoryで定義するが、
physical fileが異なること自体はname collisionを解消しない。
§18.1のordinary functionではsame-name duplicate / ordinary top-level name collisionをerrorとし、
signature差によるoverloadを認めない。

## 28.3 semantic declaration identity

**Fix**

nominal type等、identityを持つdeclarationには
source spellingとは独立したsemantic declaration identityを与える。

少なくともnominal type identityは:

- simple textual name
- source file path
- source file order
- declaration byte offset
- compiler object-file number
- future module artifact record number

そのものではない。

同じspellingでも将来異なるmodule/homeの別declarationなら別identityになり得る。

future module qualificationはdeclaration identityをlookup / nameする機構であり、
nominal semantics自体の代替ではない。

## 28.4 nominal associated home

**Fix**

各nominal dispatch typeは自身のassociated-function setを所有する。

associated registrationは§21.7に従い、
特定nominal declaration identityへsemanticに結び付く。

v0ではmodule syntaxを持たなくてもこのownershipを成立させる。

future module systemはconceptually:

```text
NominalHome(T) = defining module of T
```

のようにconcrete homeを与えてよい。

ただしfuture import / re-exportによって、
Tのassociated candidate setがopen-endedに増えるmodelにはしない。

## 28.5 files != modules != compilation units
**Fix**

次の三概念を同一視しない。

```text
physical source file
semantic module
compilation unit
```

v0では:

```text
one or more source files
    -> one semantic compilation unit
    -> no semantic module boundary
```

でよい。

futureでは、一つのmoduleを複数fileに分けてもよく、
複数moduleを一回のcompilation unitでcompileしてもよい。

future separate compilation unit境界もmodule境界と一致するとは限らない。

## 28.6 module / import / visibility

**Deferred**

### Draft 17.22 future private-representation no-foreclosure

module/import/visibilityは依然としてDeferredである。
ただし将来moduleを導入する際のsource/abstraction設計方向を、
既存§16 / §17 / §28のsemantic representationと矛盾しないよう次のように整理する。

- fixed aggregateの**representation field** はdefining module内からのみ
  source projection可能とする **private by default** を第一候補とする。
  将来explicit `public` / `transparent representation` 等のescape hatchは別に裁定し、
  fieldを永久に公開不能とするruleは固定しない。
- field read/write `@`、ref/ptr-to-field typed projection、named-field aggregate literal、
  whole named-field destructuring、および将来field patternsは
  **同じrepresentation visibility policy** へ従う方向を維持する。
  field accessだけprivateにし、named construction/destructuringから同じrepresentationを
  無制限に読み書きできる抜け道を作らない。
- sum variant/constructor/match visibilityはaggregate representation privacyから
  独立に裁定する。struct fields privateだから全sum variantsもprivateとは推論しない。
- compilerのstructural Copy/Discardable、opaque ProjectionId、typechecking/proof、
  layout metadataはfield visibilityとは独立したinternal semantic factsを保持してよい。
- ordinary whole-value operations/Copy/consumeやalready-authorized lifetime/effect mechanismは、
  fieldをprivateと呼ぶだけで新しく禁止したりaccess authorityを増減させたりしない。
  address-sensitive/private representationを公開したwhole-value move/swap等が可能なケースの
  invariant enforcementは別途所有・API・visibility設計が必要である。

これは **将来へのnon-foreclosure design direction** であり、
現v0でdefining moduleを実際に導入したり、追加のvisibility errorを生成する規範ではない。
current one visibility domain内のPair/Node source witnessは従来どおりadmissibleである。
field visibilityをまだ持たないことを理由に`@`ではなく`.`を採用しない。

v0 coreでは以下を要求しない。

- `module` declaration
- `import`
- `re-export`
- `public` / `private`
- module-qualified source names
- circular module dependency rule
- file-to-module mapping

v0はone visibility domainとして扱ってよい。

従ってrepresentation hidingを利用したabstraction enforcementはv0では完全ではない。

future module/visibility導入時も:

- nominal identity
- associated-function ownership
- ordinary vs associated lookup separation
- generic requirement semantics
- semantic dependency/effect semantics

を変更しないことを優先する。

## 28.7 separate compilation / artifact

**Deferred**

v0は以下を保証しない。

- independent source compilation
- stable module interface artifact
- stable binary library ABI
- binary-only generic library distribution
- signature-only downstream type checking
- cross-version semantic artifact compatibility

v0 compilerはwhole semantic compilation unitのsource/bodyを直接参照してよい。

generic instantiationにはgeneric bodyを、
semantic effect checkingにはcallee bodyからinferしたsummary等を
compiler内部で直接利用してよい。

compilerはperformance optimizationとして:

- parsed AST cache
- typed IR cache
- generic instantiation cache
- inferred requirement cache
- effect summary cache
- opaque projection graph cache

等を持ってよい。

ただしcache formatはlanguage semanticsではない。

## 28.8 future semantic interface freedom

**Fix**

future separate compilationでdownstream compilerが必要とするsemantic informationを:

- source
- generic body
- typed semantic IR
- inferred generic requirements
- deferred semantic obligations
- semantic effect summary
- callable dependency transformer
- current-value dependency / semantic identity post-state representation
- opaque projection graph
- その他equivalent semantic representation

としてtransportしてよい。

> **public semantic interface = source-level signature only**

とは規定しない。

これによりbinary-only compatibility要求のために
generic semanticsやeffect semanticsをerasure等へ歪めることを避ける。

## 28.9 semantic transparency requirement

**Fix**

future separate compilation / caching / module artifactはoptimization / packaging mechanismである。

同じsemantic programについて、
single-compilation-unitでbodyを直接見た場合とartifact経由の場合で:

- name resolution
- associated lookup
- generic validity
- availability checking
- semantic dependency checking
- current-value dependency / scope-exit checking
- place/effect conflict checking

のlanguage-level resultを意図的に変えてはならない。

artifactが必要情報を表現できない場合、
language semanticsを弱めるのではなくartifact representationを拡張するか、
source / richer semantic representationを要求する。

---

# 29. errors / failure model

v0 に exception / panic はない。

通常予想される失敗はvalueとして表現する。

主に:

- `Option<T>`
- `Result<T,E>`

を用いる。

v0では`?`等の専用propagation syntaxを要求しない。early returnは§26のvalue-producing `match` + `return`で表現できる。

を想定する。

fatal diagnostic trap は recoverable failure mechanism ではない。

---

# 30. UB

少なくとも以下は NewLang UB になり得る。

- unchecked precondition violation
- assert false
- invalid ptr -> ref assumption
- dangling / dead incarnation を live と仮定
- invalid alignment / range
- invalid lifetime transition
- invalid integer precondition
- invalid value conversion precondition
- requires function precondition violation
- LifetimeDomain finalization precondition violation
- その他 specification で precondition violation と定義されたもの

ordinary safe API を合法的に使用した caller は、その API 内部の unchecked obligation の責任を負わない。

---

# 31. C interoperability / migration

v0 native core semantics は C ABI に合わせて歪めない。

方針:

- C frontend / compatibility frontend を別層に置く
- shared semantic IR を検討する
- C pointer arithmetic 等は compatibility primitive へ lowering する
- native aggregate layout と C aggregate layout を同一視しない
- native aggregate / sum はforeign boundaryを越えるだけではC ABI representation identityを得ない
- C aggregate boundaryを提供する場合は、明示的C compatibility representationとのsemantic field / variant marshallingを用いる
- raw native aggregate bitcopyをdefault C marshalling ruleとしない
- C calling / return classificationはtarget-specific compatibility/backend resultであり、source ownership / lifetime semanticsではない
- compatibility frontend / generated shimがtarget C compilerへexact ABI loweringを委ねることを許す

C ABI aggregate compatibility、stable native ABI、direct target-specific aggregate classifierは v0 core の必須要件ではない。
normative FFI surface自体は§34のとおりDeferredである。

---

# 32. concurrency

**Deferred**

v0 は single-thread を前提とする。

将来:

- ref は thread-local capability
- ptr は persistent token として thread crossing 可能
- safe ref acquisition は synchronization / protection protocol を必要とし得る
- hazard / epoch / RCU / mutex 等を lifetime stability mechanism として統合可能

現在の LifetimeDomain semantics は future concurrency でそのまま静的 loan だけを意味するとは限らない。

重要:

> lifetime stability != noalias

---

# 33. compiler resource semantics

language semantics ではなく implementation requirement として、generic monomorphization に対して少なくとも以下を持つことを推奨する。

- instantiation memoization
- exact cycle detection
- recursion / expansion depth limit
- total instantiation budget
- graceful resource-exhaustion diagnostic
- semantic invalidation summary memoization
- place/effect summary normalization
- opaque projection graph canonicalization
- symbolic `Apply` memoization
- callable result-dependency expression memoization
- recursive call-summary fixpoint / SCC handling
- current-value dependency-state memoization / widening
- whole-compilation-unit analysis cache observation
- post-state precision-loss / Unknown observation
- code-size observation tooling

具体的 threshold は v0 specification では固定しない。

---

# 34. v0 Draft 17.4 の Provisional / Deferred / implementation-later 一覧

v0 compiler の本格実装前または実装中に詰める。

Draft 13でsemantic checker実装前に必要だった:

```text
canonical structural current-state
dependency ownership
place-owned state / value-owned package separation
current-value fact identity
candidate post-state well-formedness
```

は引き続きProvisionalである。

Draft 14ではさらに§24で:

```text
overlap-safe raw byte copy
borrowed Storage authority
claim-relative offset
opaque lifetime-root relocation semantics
```

をProvisionalに進めた。

これらの具体的compiler representationは
`NewLang_v0_semantic_checker_model_Draft17_1.md` をbaseline reference modelとして用いる。
Draft 17.2追加operationのchecker loweringはclosure vectors / implementation updateで補う。
Draft 17.3はdynamic authority ruleとlayout-knowledge boundaryのsemantic consolidationであり、
新しい必須source primitiveを追加しない。M6.2 / M6.3 prototypeをreference pressure modelとして用いる。
Draft 17.4はM7.3–M7.5のbackend/interop pressureをadjudicateし、semantic mechanismを増やさず、
FFI/function-pointer/general external-backing surfaceのv0 statusをDeferredへ閉じる。

Draft 17.4で特に残すProvisional / Deferred / implementation-later事項:

- rooted dynamic-region responsibilityのexact source carrier / receipt/token spelling
- safe prefix / two-range helper APIとregion consume -> whole `Storage` surface
- compiler-provided layout knowledgeを`Layout<T>`等へmaterializeするかcompile-time eraseするか
- layout witnessのexact query API
- address-sensitive valueのin-place lifetime termination / relocation policy
- future zero-sized storable objectのlogical multiplicity model
- FFI / external backingからdynamic region responsibilityをadoptする具体surface (**Deferred**; authority-conservation rule自体はnormative)

1. `storage_len` / `storage_addr` / `copy_raw_bytes` の最終surface spelling
   - semantic parameter structureとordinary-ref authority ruleは§24でProvisional
   - `storage_addr`のauthority-free observation semanticsと§9.3 coherenceはDraft 17.2 closureで定義
   - named arguments / wrapper / intrinsic spellingはAPI polishで決める
2. opaque lifetime-root relocation の最終source spelling / destination raw-responsibility carrier / runtime layout carrier / fresh-token result carrier
   - governing-domain preservation / occupancy conservation / same-place semantics / fresh provenance requirementは§24でProvisional
3. loan primitive の最終 surface syntax（span loan/materializationを含む）
4. LifetimeDomain の concrete construction / transfer / finalization API surface
5. Allocation / allocator の concrete surface API と failure representation
6. general external/static backing API — **Deferred from v0 normative surface**
   - ordinary-safe import obligation自体は§3.1でnormative
   - shared / aliased / device viewをsafe `BackingRegion`へpromotionしないruleもnormative
   - v0 target validationではminimal experimental platform / unchecked hookを使用してよい
   - general ergonomic import/adoption API、multi-view model、device/MMIO semanticsはfuture workとする
7. general sum declaration の最終surface spelling
   - Draft 17.10でknown closed sumに対するqualified constructor + match exact source profileは固定した
   - general sum declaration grammar自体は引き続きProvisional
8. `consume_array` の最終surface spelling
   - whole-value / exact-once / no-partial-move semanticsは§25.2aでDraft 17.2 closure
9. explicit trap / abort / halt primitive
10. persistent function pointer — **Deferred from v0 core/API**
   - existing nonescaping callableとは別のpersistent captureless code-pointer facilityとして将来追加できるspaceを残す
   - known / finite-known targetはexisting body-sensitive analysisを再利用でき、unknown targetは`Unknown`へfallback可能であることをM7で確認済み
   - v0 callableをpersistent/escaping用途へ歪めない
11. normative basic FFI surface — **Deferred from v0 core/API**
   - FFI-specific effect / no-retain / synchronous-callback等のsource contract spellingは固定しない
   - raw out-locationを渡すcaller-provided storage APIも固定しない
   - successful foreign constructionからfresh typed lifetimeを開始するprivileged transitionは§14のextension pointだけを予約し、source primitiveはDeferred
   - foreign-retained location/callback、foreign unwind/non-local transferのsafe semanticsはDeferred
   - raw representationからnontrivial semantic `ValuePackage`を構成するcontract/type boundaryもDeferred
   - experimental compiler hook / C compatibility frontend / generated shimはvalidation目的で使用してよい
12. direct C aggregate ABI lowering / aggregate varargs optimization — **implementation-later**
   - native semanticsやFFI source APIとは独立したbackend concern
   - initial production compilerはgenerated C shimへexact ABI classificationを委ねてよい
   - target-specific direct loweringは実需要とdifferential testingに応じて追加する

array / span authority modelはDraft 10で:

```text
Array<T,N>
scope-bound span<read,T> / span<write,T>
no persistent range token
```

として **Provisional** に進め、Draft 12でも維持する。

Draft 11ではさらにtyped semantic:

```text
swap(ref<write,T>, ref<write,T>) -> unit
```

を **Provisional** に追加し、Draft 12でも維持する。
raw/uninitialized memory exchangeやgeneral relocation semanticsはこの`swap`へ統合しない。

Draft 12ではその破壊試験から、transient value / memory current valueを統一する:

```text
semantic value package
current-value dependency state
surviving-dependency rule
scope-exit compatibility
function/callable boundary non-laundering
```

を **Provisional** に追加した。

`store` / `destroy` はvisible value semanticsではそれぞれ`replace + discard` / `take + discard`相当だが、
dependency-survival checkingではold packageを外へ返さない一つのcombined transitionとして扱う。

Draft 13ではさらに、aggregate root / structural subplaceのcurrent stateを
canonical structural current-stateとして一つのtree/view modelへ整理し、
dependency ownership、current-value fact identity、candidate post-state well-formednessをProvisionalに追加した。

Draft 14ではPrototype 10–18の破壊試験を踏まえ、
新しいgeneral ownership policyを追加せず、
§24のraw byte copy / borrowed Storage authority / opaque root relocationだけを
新たなProvisional semantic surfaceとして統合した。

dynamic occupancy bridge、fallible cleanup、narrow control-subplace exclusivity、
workloadごとのstable allocation / logical handle policyは
既存mechanismで表現できたためlanguage coreには追加しない。


Draft 15ではDraft 14全体レビューを踏まえ、
§24に残っていたsemantic hole / special-case semanticsを閉じた。

特に:

- opaque relocationでsource governing LifetimeDomainをdestinationへ保存
- raw occupancy responsibility conservation
- same-placeをBackingRegion identity + exact rangeで定義
- same-place no-opからending-authority requirementを除去
- `ref<read,Storage>`専用current-value stabilityを削除
- unspecified raw representation state / access property / fresh destination provenanceを明文化

した。

新しいgeneral mechanismは追加していない。

Draft 16ではDraft 15全体破壊レビューを踏まえ、次を閉じた。

- root placement backing relationをplace/state-owned stateとして明文化
- distinct live BackingRegion identitiesのordinary-safe non-alias invariantを追加
- `into_slot<T>`をexact `sizeof(T)` rangeへ限定
- safe field-by-field aggregate constructionをDeferredへ移動
- opaque distinct relocationでplace-owned structural stateをfreshenし、ValuePackageだけをtransferすると明文化

これらも新しいgeneral ownership policyではなく、既存のplacement / occupancy / value-transfer境界のclosureである。

Draft 17ではAPI polish前のclosure reviewを踏まえ、さらに:

- root governing `LifetimeDomain` relationをplace/state-owned stateとして明文化
- ordinary `take` / consume-outではそのrelationをValuePackageへtransferせず、fresh root lifetime-start側でrelationを作ると明文化
- opaque relocationは同じ`DomainId`へのfresh governing relationを作るspecial transitionだと整理
- safe `Storage` / `slot` / `addr`からfuture incarnation用`ptr<T>`をmintするmechanismをv0非導入と決定
- stale partial-aggregate construction wordingをStorage/slot + dynamic metadata modelへ整理

した。新しいgeneral pointer reservation / construction typestate mechanismは追加していない。

Draft 17.3ではM6.2 / M6.3のpressure testと外部調査を踏まえ、dynamic container boundaryを次のように整理した。

- metadataはoccupancyを記述するがauthorityをmint / eraseしない
- hidden vacant/live responsibilityはBackingRegion/root originに結び付いたownerに保存する
- dynamic claim extractionはauthority reconstructionではなくscoped responsibility transferとする
- whole `Storage`はmetadataからrecoverせず、explicit mergeまたはrooted ownerのconsumeで返す
- transition-local guardはsteady-state metadataと別の一時responsibility ownerとして許す
- opaque generic typeのcompiler-provided layout knowledgeをmemory authority / ABI exposureから分離する
- exact receipt/token / `Layout<T>` source spellingはProvisionalに残す

compiler dynamic initialized-index set、implicit object creation、general metadata-derived authority reconstructionは導入していない。


LifetimeDomain / Storage等のauthority-bearing valueのswap自体は一律禁止しない。
exact identity trackingを失った場合は後続safe operationをconservativeにrejectしてよい。

ただし以下は意図的にDeferredする。

- functionからborrowed ref/spanを返すgeneral scope polymorphism
- persistent range token / dangling span
- range-local lifetime-ending authority
- dynamically-many independent LifetimeDomainを束ねるrange loan
- general index/range disjointness solver
- precise interval effect algebra
- source-visible lifetime parameter / region polymorphism
- general source-visible effect annotation
- stable general interprocedural post-current-value / relational state transformer language

module / import / visibility / separate compilation / stable semantic artifact encoding は
Draft 9以降、意図的に **Deferred** とする。

v0ではone semantic compilation unitを採用し、
future導入のために必要なnominal identity / associated ownership / semantic-interface freedomだけをFixする。

binding / control flow / ordinary definite initialization は Draft 2 以降で、
single-assignment + value-flow + availability analysis の Provisional model に置き換えた。

Copy / Discardable property system は Draft 3 以降で Provisional に固定した。

replace / store / take / destroy / consume-out の統一モデル、
lifetime root、semantic dependencyの前身となるcurrent-value dependency、LifetimeDomain transfer/finalization split は
Draft 4 以降で Provisional に固定した。

BackingRegion / Allocation authority / backing dependency /
Storage split-merge / Storage-slot roundtrip / dynamic claim bridge は
Draft 5 以降で Provisional に固定した。Draft 17.3ではdynamic bridgeのauthority semanticsを
metadata reconstructionからrooted responsibility transferへ狭めた。

closed nominal sum / conditional payload occurrence /
semantic dependency / consuming+borrowed match / exhaustiveness /
`Variant(_)` / `Option` / `Result` semantics は
Draft 6 以降で Provisional に固定した。

hidden dependency propagation / hidden phi-block argument /
loop-carried dependency / function parameter propagation /
compiler-generated semantic invalidation summary /
ptr provenanceとblocking dependencyの分離は
Draft 7 以降で Provisional に固定した。

interface-relative structural place /
`Value`・`Occurrence` dependency abstraction /
`Change`・`Reset`・`EndRoot`・`Unknown` effect algebra /
summary substitution / opaque projection identity /
symbolic `SummaryVar` / callable result dependency /
generic deferred semantic compatibility obligationは
Draft 8 で Provisional に固定した。

one semantic compilation unit / declaration identity / closed associated ownership /
future semantic-interface freedomはDraft 9でFixした。

scope-bound contiguous `span<read/write,T>` / zero-length semantics /
Array -> span / dynamic-container localized bridge /
no persistent range tokenはDraft 10でProvisionalにし、Draft 12でも維持した。
Draft 17.3ではspan / container metadataがauthority originではないことを明文化した。

実装時には特に:

- large state の destructure/reconstruct boilerplate
- loop parameter の肥大
- callable block capture restriction
- source-level `move` keyword 不在の diagnostics
- borrowed spanをreturnできないことによるAPI friction
- coarse LifetimeDomainがspan外のcontainer operationまで止める頻度
- coarse range effect summaryによるfalse positive
- current-value dependency state数 / max dependency-set size
- body-sensitive call analysisのcompile time / peak memory
- function / callable summary cache hit率とSCC fixpoint iteration数
- may-set / `Unknown` widening回数
- direct callでは通るがwrapper化でprecision lossによりrejectされる件数
- LifetimeDomain / Storage等のexact identity correlation lossでsafe operationがrejectされる頻度
- scope-exit compatibility rejectionの集中箇所

を観測し、必要なら Draft 17 以降で修正する。

---

# 35. v0 Draft 17.3 の判断基準

この仕様は「正しい最終仕様」であることを目的としない。

v0 compiler を作りながら、以下を観測する。

- `unchecked` がどこに集中するか
- LifetimeDomain が library author にとって自然か
- coarse domain が実用上どれだけ不便か
- non-Discardable generic API が自然か
- negative property restriction (`noncopy` / `nondiscardable`) が十分か
- replace/store と take/destroy のlifetime boundaryがsystems codeで自然か
- `swap` がnon-Copy in-place algorithmsを十分小さく支えられるか
- same-place `swap` no-op semanticsがdiagnostics / optimization / dependency checkingで自然か
- typed `swap` / `take + initialize` / raw byte copy / opaque root relocationの境界がlibrary実装で自然か
- ordinary `ref<read,Storage>`をspecial stability無しでraw-copy authorityとして使う区別がlibrary author / compiler diagnosticsに自然か
- raw backing byte mutationを`Change(StoragePlace)`としないmodelがoptimization / diagnostics双方で明瞭か
- persistent raw-range token無しでgap buffer / packed page / allocator / runtime codeを自然に書けるか
- opaque relocationでsource-self-overlapを許しthird-live-object overlapだけを止めるruleがGC/runtimeで十分か
- opaque relocationのunchecked preconditionがruntime/allocatorへ局所化できるか
- lifetime root preconditionがcontainer/allocator実装で過度なuncheckedを要求しないか
- BackingRegion / Allocation separationがallocator / arena / containerで自然か
- root placement backing relationとvalue-owned backing stateの分離がchecker / diagnosticsで自然か
- root governing-domain relationとvalue-owned `LifetimeDomain` identityの分離がchecker / diagnosticsで自然か
- distinct live BackingRegion non-alias invariantがordinary safe codeでは十分で、OS/FFI special aliasをlocalized boundaryへ閉じ込められるか
- full-range Storage requirementがdeallocation APIを過度に煩雑にしないか
- rooted dynamic-region claim extractionのtrusted proof obligationをcontainer内部へ局所化し、authority conservationを機械的に保てるか
- backing dependency trackingがlexical storageで過度に複雑化しないか
- semantic dependency trackingが局所的に保てるか
- semantic value package / current-value stateの概念がlibrary codeで自然か
- canonical structural current-stateがparent/child stateの二重管理を避けつつ自然に実装できるか
- dependency ownershipをstructural subvalueへ保持するmodelがfalse positiveとmetadata量の両方を抑えられるか
- exact `ValueFact` / `OccurrenceFact` とabstract effect summaryの分離がdiagnostics / implementationで明瞭か
- candidate post-state well-formedness checkerがprimitiveごとのspecial-caseを増やさず実装できるか
- surviving-dependency ruleが`replace/store/take/destroy/swap`を不必要に止めないか
- scope-exit compatibilityだけでfunction/callback/loopの短寿命dependency escapeを十分小さく説明できるか
- hidden dependency phi/may-set近似がcompile-time/state explosionを起こさないか
- structural subplace granularityがfield/payload codeで十分で、general heap-shape analysisを要求しないか
- authority identity correlation lossが`LifetimeDomain` / `Storage` codeでuncheckedを急増させないか
- place-relative effect summaryがwhole-compilation-unit compiler内で小さく保てるか
- opaque projection graphが将来visibilityを追加してもrepresentationを過度に露出しないか
- physical file boundaryをsemantic boundaryにしない方針がtooling上自然か
- nominal associated ownershipがmodule無しでも明瞭に実装できるか
- future artifactをsignature-onlyに固定しない方針でseparate compilation余地を保てるか
- symbolic `Apply` / callback result dependencyがcompile-time/state explosionを起こさないか
- public summary wideningをbreaking contractとして扱う運用が現実的か
- generic deferred semantic obligationがdiagnostic上理解可能か
- pointer graph effectの`Unknown` wideningが実用コードを過度にrejectしないか
- unknown/ambient effect fallbackが実用コードを過度にrejectしないか
- lexical dependency lifetimeでergonomicsが十分か
- payload occurrence dependencyがordinary container/state codeで過度にconservativeでないか
- borrowed match中のpotential alias call rejectionが実用上許容できるか
- consuming match + non-Discardable payloadが自然か
- `Variant(_)`だけでv0 pattern ergonomicsが十分か
- `?`無しの明示的Result propagationがv0として許容できるか
- address-sensitive invariantをprogrammer responsibilityに残す境界が実用的か
- dependent generic lookup が十分か
- inferred requirements の可視性が十分か
- result-type rule が過度に窮屈でないか
- safe field-by-field aggregate constructionをDeferredにしたことでreal systems codeへ過度な制約が出ないか
- safe pre-lifetime ptr mintingを持たないことでself-referential/intrusive constructionに許容不能なfrictionが出ないか
- dynamic partial initializationがsteady-state metadata + rooted responsibility transferだけで十分か
- immutable binding / value-flow model が real systems code で過度な boilerplate を生まないか
- loop-carried state が過度に肥大しないか
- explicit `move` keyword 不在でも diagnostics / ownership transfer が十分明瞭か
- compilation time / memory が許容範囲か
- `span<read/write,T>` がrefのrange版として理解可能か
- persistent range token無しでもreal systems APIを自然に書けるか
- borrowed span return不可がparser / range library等で過度なboilerplateを生まないか
- Array -> span / subspan / element projectionだけでfixed-array codeが自然か
- dynamic containerのspan materialization boundaryをlibrary内部へ局所化し、metadataからaccess authorityをmintしない設計が自然か
- common/coarse LifetimeDomainによるspan stabilityがcontainer操作を過度に止めないか
- overlapping write spansを許す`write != exclusive`がsingle-thread systems codeで自然か
- zero-length spanがpointer sentinel無しで自然に実装できるか
- coarse range effect summaryが実用コードを過度にrejectしないか
- span導入がpointer arithmetic / one-past等のC semanticsをnative coreへ逆流させないか
- C migration path が現実的か

v0 で不自然さが出た設計は、互換性よりも修正を優先してよい。
