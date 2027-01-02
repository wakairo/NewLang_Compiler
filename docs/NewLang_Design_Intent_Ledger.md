# NewLang Design-Intent Ledger（旧案・設計意図の索引）

> Status: **non-normative historical evidence index**（旧案の保管庫・将来の再裁定メモ）
>
> **canonical authorityではない。** 現行言語規則は必ず
> [CURRENT_SPEC.md](reference/CURRENT_SPEC.md) が指す `NewLang_Compiler/main` のDraftで確認する。
>
> 必須の使い方: [NewLang_Design_Decision_Procedure.md](NewLang_Design_Decision_Procedure.md)
>
> 初回監査: [Issue #153](https://github.com/wakairo/NewLang_Compiler/issues/153);
> 再発防止: [Issue #154](https://github.com/wakairo/NewLang_Compiler/issues/154)

## 1. この台帳の読み方

この台帳が答えるのは **「かつて何を検討し、何が未解決か」** である。
現在正しいプログラムの定義や承認された言語機能はcanonical Draftが決める。

各IDは長期追跡可能な識別子とし、旧案を変更した場合も行を削除せず、
新規Issue/PR、理由、結果をlinkする。行のstatusは説明上のもの:

- **ADOPTED**: mainにmergeされた現行Draftに反映された設計判断（範囲を限定して記す）。
- **DEFERRED / OPEN**: 検討したが現在のnormative source languageでは未導入・未確定。
- **BOUNDED**: 一部の閉じたprofileにのみsource/semantic規則が採用され、一般構文は未確定。
- **SUPERSEDED**: かつての試行/採用案がreview付きで変更された。証拠は消さない。
- **EXPERIMENTAL**: 実験レポートの設計/テスト結果でありnormativeではない。
- **REJECTED (reason recorded)**: 明示的な裁定と根拠がある場合だけ使用する。

同一IDに採用済みの部分とDeferredの部分があれば、**両方を明示する**。
Draft/Issueの未merge候補は `PROPOSED (unmerged)` と表記し、ADOPTEDにしない。

## 2. 初期ledger（2026-10-08、Issue #153の監査結果）

### DI-001 — source punctuation: `.` / `::` / `@`

- **検索語:** field access, dotted, member, constructor, receiver, chaining, qualification, visibility
- **旧案:** Draft17.2ベースの非規範break-testとM0 frontend実験では
  `x.f(...)`をreceiver-call、`Foo::f(...)`をqualification、
  `x@field`をtyped representation field projectionとして分離した。
- **中間の変更:** Draft17.10では `SumType.Variant`、Draft17.20では
  `local.field` をclosed source grammarとして採用した。
  旧experimentとの差をその時点で十分に比較・記録していなかった。
- **現状:** **ADOPTED / BOUNDED**。
  [Issue #150](https://github.com/wakairo/NewLang_Compiler/issues/150) /
  [PR #151](https://github.com/wakairo/NewLang_Compiler/pull/151)のレビュー・mergeにより
  Draft17.22 §17.1のbounded Pair fieldは `local@field`、
  §26.3のclosed sum constructorは `SumType::Variant`。
  `.` は将来のreceiver/chainingのために予約しただけで、receiver-callは未導入。
- **将来の確認点:** 一般member、nested/ref/ptr field projection、
  receiver eligibility、module-qualified callsを導入するとき再照合する。
  symbolic semantic `Place.field(ProjectionId)` はsource punctuationではない。
- **出典:** 旧 `NewLang_v0_module_private_receiver_surface_breaktest.md`、
  旧 `NewLang_FrontEnd_M0_REPORT.md`（いずれもnon-normative）、
  [#153](https://github.com/wakairo/NewLang_Compiler/issues/153)、
  [#150](https://github.com/wakairo/NewLang_Compiler/issues/150)、[PR #151](https://github.com/wakairo/NewLang_Compiler/pull/151)。

### DI-002 — defining-module-private representationとtransparent escape

- **検索語:** private fields, visibility, construction, destructuring, opaque fields, intrusive, transparent, sum visibility
- **旧案:** field projection・named aggregate construction・named whole-value destructuring・
  将来field pattern・interior ref/ptr projectionは同じrepresentation visibilityに従う。
  defining module内部を第一候補とし、public/transparent representationは将来追加の余地を残す。
  sum variant visibilityは独立に扱う。
- **現状:** **DEFERRED / DIRECTION PRESERVED**。
  Draft17.22 §28.6にno-foreclosureとして記録したが、
  v0は依然one visibility domainで、module/private accessを実装していない。
- **将来の確認点:** `Self`、module/file mapping、public/transparent API、
  intrusive node / simple Point、sum variant accessとの分離。
- **出典:** 旧 `NewLang_v0_module_private_receiver_surface_breaktest.md`、
  [#153](https://github.com/wakairo/NewLang_Compiler/issues/153)、[PR #151](https://github.com/wakairo/NewLang_Compiler/pull/151)。

### DI-003 — module primary nominal type / `Self`

- **検索語:** module Foo, primary nominal, Self, declaring module, module-owned type
- **旧案:** `module Foo` はprimary nominal type `Foo`を持ち、
  そのmodule内の `Self` はprimary nominal typeを意味するという実験案。
- **現状:** **DEFERRED / OPEN**。
  Draft17.22 §28.6のmodule/import/visibilityはDeferred。
  現行sourceへ `Self`やmodule-primary-type mechanismを読み込まない。
- **将来の確認点:** 主たるnominalを持たないmoduleの可否、
  複数type、representation privacyとの関係、generic primary type。
- **出典:** 旧 `NewLang_v0_module_private_receiver_surface_breaktest.md`、
  [#153 AUDIT-LEGACY-02](https://github.com/wakairo/NewLang_Compiler/issues/153)。

### DI-004 — explicit `self` parameterとreceiver-call eligibility

- **検索語:** self, receiver, x.f(a), f(x,a), associated lookup, lexical selection, bound method
- **旧案:** 第一引数名 `self` のordinary functionをreceiver-call可能とし、
  `x.f(a)` は `f(x,a)` と同じFunctionIdへ解決できる。
  implicit borrow/derefやbound-method valueは導入せず、
  lexical/associated candidate selection後にtype compatibilityを確認し、
  mismatch時に別categoryへfallbackしないというM0実験結果。
- **現状:** **DEFERRED / OPEN**。
  Draft17.22 §21.6–§21.8のfirst-argument associated lookupはcanonicalだが、
  explicit `self`のsyntactic eligibilityや `x.f(a)` はまだnormative sourceではない。
  `.` はDI-001どおり将来用。
- **将来の確認点:** `self`という名前が必須か、extension function、
  ownership transfer vs explicit loan、selection/no-fallback、
  ordinary/associated coherence、callable values。
- **出典:** 旧 `NewLang_v0_module_private_receiver_surface_breaktest.md`、
  旧 `NewLang_FrontEnd_M0_REPORT.md`、
  [#153 AUDIT-LEGACY-02](https://github.com/wakairo/NewLang_Compiler/issues/153)。

### DI-005 — generic primary typeと `Self<T>`

- **検索語:** generic Vec, module Vec, primary generic, Self<T>, type instantiation
- **旧案:** `module Vec` / primary `Vec<T>` / `Self<T>` の関係は
  旧break-testでも**未解決問題**だった。
- **現状:** **DEFERRED / OPEN**。
  generic checking/monomorphizationのcanonical semanticsから
  module source grammarやgeneric primary-type ownershipは導かない。
- **将来の確認点:** primary typeのtype argumentsをどのscopeでbindするか、
  specialization/instance毎のtype/module identity、
  `Self<T>`の必要性と代替表記。
- **出典:** 旧 `NewLang_v0_module_private_receiver_surface_breaktest.md`、
  [#153 AUDIT-LEGACY-05](https://github.com/wakairo/NewLang_Compiler/issues/153)。

### DI-006 — lexical loan source spelling

- **検索語:** loan read, loan write, loan_read, loan_write, loan_read_ptr, exclusive, lexical block
- **旧案:** non-normative `NewLang_v0_surface_Draft1.md` には
  `loan read place as r { ... }`、`loan write place as r { ... }`、
  exclusive read/write版という4-mode統一syntaxがあった。
- **現状:** **BOUNDED / final OPEN**。
  Draft17.18/17.19の `loan_read(local){|r|...}`、
  `loan_read_ptr(ptr){|r|...}`、`loan_write(local){|w|...}` は
  targeted source profile。Draft17.22 §13.8はfinal/general loan syntaxをProvisionalに残す。
- **将来の確認点:** 一般loan surfaceを固定する際、両案を比較する。
  `loan_read`を実装した事実だけで他のloan mode/APIを不当にforecloseしない。
- **出典:** 旧 `NewLang_v0_surface_Draft1.md`、
  [#153 AUDIT-LEGACY-03](https://github.com/wakairo/NewLang_Compiler/issues/153)。

### DI-007 — ref / ptr `@field` source expansion

- **検索語:** field projection, ref<write,S>@field, ptr<S>@field, ptr dereference, place
- **旧案:** fieldのtyped source projectionとして
  `value@field`、`ref<read,S>@field`、`ref<write,S>@field`、
  `ptr<S>@field` を検証した。
- **現状:** **BOUNDED / Deferred extension**。
  Draft17.22 §17.1の実ソースはexact Pair direct lexical-local fieldのみ。
  §17.2等のprojection/liveness semanticsから
  ref/ptr baseのgeneral source grammarやimplicit dereferenceを自動導入しない。
- **将来の確認点:** access amplification禁止、root stability、
  field privacy、ptrがderef不可である点とtyped ptr projectionの区別。
- **出典:** 旧 `NewLang_v0_module_private_receiver_surface_breaktest.md`、
  [#153 AUDIT-LEGACY-04](https://github.com/wakairo/NewLang_Compiler/issues/153)。

### DI-008 — 保存された旧workload由来の追加候補

- **検索語:** storage_addr, consume_array, raw Storage, Array<T,N>, non-Discardable
- **旧案:** workload validationで
  `storage_addr`（住所の観測 != authority）と
  `consume_array`（Array全体をconsumeし非Discardable elementを
  exactly once分解、partial moveを露出しない）が候補として現れた。
- **歴史上の採用:** **PRESERVED in canonical semantics**。Draft17.22 には両方が記載され、旧案の意図が継承された。
- **v0 第一束の候補（未採用）:** 公開 `storage_addr` を Deferred とする提案は [DI-035](#di-035--v0-第一束exact-layoutraw-bytes動的-claimアドレス観測issue-2238) を参照。`consume_array` は §25.2a の whole-value consuming decomposition として維持する。
- **出典:** 旧 `NewLang_v0_surface_Draft1.md`、
  旧 `NewLang_v0_identity_validation_SurfaceDraft1.md`、
  [#153 AUDIT-LEGACY-07](https://github.com/wakairo/NewLang_Compiler/issues/153)。

### DI-009 — dynamically allocated single root / exact layout / failure branch (Issue #169)

- **検索語:** heap_allocate, try_allocate_one, Allocation, Storage, slot, lifetime_domain, initialize, destroy, finalize_domain, deallocate, layout, failure
- **旧候補:** non-normative `NewLang_v0_surface_Draft1.md` §6–§8, §33では
  `heap_allocate(sizeof(Record),alignof(Record))`をsuccess-onlyに書き、
  `into_slot<Record>` / explicit `lifetime_domain` / lexical ordinary and
  exclusive domain loans / `initialize` / `destroy` / `into_storage` /
  matching `heap_deallocate`をworkload-testedした。
  allocator failure/error branchや既存bounded source grammarは未確定だった。
  `NewLang_v0_surface_Draft1_1.md`も同系の候補を保持する。
- **現canonical:** Draft 17.24 §3.2は下記closed profileを固定し、
  §3.1–§3.4, §13, §14, §23.1, §26, §29の責任・lifetime規則を再利用する。
  general native allocator、general layout witness、final loan syntaxは未固定。
- **候補状態:** **ADOPTED / BOUNDED** (Issue #169 / merged PR #170、
  independent Coordination ACCEPT)。
  exactly completed bounded recursive nominal `H`について
  compiler-authorized exact `sizeof(H)`/alignで1 backingを割り当て、
  `Option<OneBacking>`の`None`/responsibility-bearing`Some`を返す
  closed source profileを選定。生存終了とdeallocationの責任は
  `Allocation`、`Storage`、`slot<H>`、`LifetimeDomain`で明示する。
- **裁定・未決定:** **KEEP** distinct backing/occupancy/domain/ptr authority、
  explicit releaseとold surfaceのseparation。
  **INTENTIONALLY REPLACE（本profileに限る）** success-only
  `heap_allocate(size,align)`表記をfailure-aware exact H operationに。
  **DEFER** general allocator interface/trait、general
  `Layout<T>` spelling、FFI/C ABI/native struct offsets、fallible init、
  multiple dynamic roots、final unified loan syntax (DI-006)。
- **Issue #183 targeted source reopening: ADOPTED / BOUNDED.**
  Draft17.25までは複数live Hのsource admissionはDeferredだった。
  canonical Draft17.26は同じcompleted nominal Hに限り、
  outer Some-arm内部のsecond `try_allocate_one<H>()`という
  **two static allocation sites / maximum two live distinct H roots**と
  nested `Option<OneBacking>` consuming matchの三経路だけを許す。
  first Noneはzero owners、second Noneはhead ownersだけを
  手動cleanup、both Someは別`R_h/R_t`・`D_h/D_t`で
  heap-head linkへheap-tailのptrを格納しtail自身のD_tでreloan後、
  両方のaffine owner/domain/full backingをexactly once解放。
  **KEEP** old experimental and current explicit
  Allocation/Storage/slot/LifetimeDomain separation、per-call failure,
  §3.1 disjoint backing、DI-010 scoped ref/field rules。
  **INTENTIONALLY REPLACE** multiple live allocated H
  **source fence only for two static calls**。
  **DEFER** third/unbounded roots、general allocator/layout、
  ownership policy、FFI/external alias、modules、unified loan syntax。
  旧experimental Surface Draft1/1.1はsuccessful explicit allocation
  sketchであり、two nested fallible Option worldsの実証ではなかった。
  旧M9チャット全文未監査。
  [PR #184 Coordination ACCEPT](https://github.com/wakairo/NewLang_Compiler/pull/184#issuecomment-6054622279)
  とmerge `1c089ba933a31d73fc16013fdaee638741f13f3f`によるsource採用。
  production checker / two-H nativeの証明とは区別する。
  [Issue #183](https://github.com/wakairo/NewLang_Compiler/issues/183)。
- **レビュー注意:** source designはcanonical採用済み。
  product North Star successやnative heap executionをこのdesign aloneで主張しない。
  full old `NewLang_M9` chat は完全照合できていない。
- **出典:** [Issue #169](https://github.com/wakairo/NewLang_Compiler/issues/169)、
  [PR #170 Coordination ACCEPT](https://github.com/wakairo/NewLang_Compiler/pull/170#issuecomment-6051813657)、
  [Issue #168](https://github.com/wakairo/NewLang_Compiler/issues/168)、
  `NewLang_v0_surface_Draft1.md`, `NewLang_v0_surface_Draft1_1.md`、
  `docs/reference/CURRENT_SPEC.md`。

### DI-010 — heap H scoped root reloan / ref-base link projection (Issue #176)

- **検索語:** ref_from_ptr write, ref<read,H>@link, ref<write,H>@link, ref-based field, read authority, scope, ProjectionId, ptr dereference
- **過去のnon-normative根拠:** `NewLang_v0_module_private_receiver_surface_breaktest.md`
  (Draft17.2ベース)は`value@field`のCopyと
  `ref<read/write,S>@field`のmode-preserving typed ref projection、
  `ptr<S>@field`のlocation-only projectionを**明示的に別操作**として提案した。
  さらに旧`NewLang_v0_surface_Draft1.md`の初期実験は
  `r.field`/`w.field`という旧punctuationだが、
  read/write mode保持とptr非derefは同じ意図だった。
- **採用前のcanonical:** Draft17.24 §10.1はproper provenance/liveness/stability
  とread/write backing permissionに基づくptr→ref core semanticsを持つが、
  §3.2 sourceではallocated Hの`ref_from_ptr(read,p,stable)`のみ。
  §17.1 coreにはmode-preserving fixed field projectionがあるが、
  actual `@link`は**direct lexical H local-only**。
- **今回の判断:** **ADOPTED / BOUNDED**。
  [PR #177独立Coordination ACCEPT](https://github.com/wakairo/NewLang_Compiler/pull/177#issuecomment-6053120459)
  とmain merge `060731a121cb29ba6cfe2559d135a4736c3dc429`により
  Draft17.25 §§10.1/17.1のclosed sourceとして採用。
  source採用はproduction/native実行実績を意味しない。
  `ref_from_ptr(write,p,stable)`でexplicit-domain-backed
  write-authorized H root refを取得し、そのscoped ref bindingから
  committed link fieldだけ`r@link`で
  `ref<read/write,Option<ptr<H>>>`へmode-preserving projection。
  bounded `read(r@link)` Copy / `replace(w@link,...) ` ordinary write。
  **read→writeは不可**。
- **§4.2 disposition:** historical ref-base typed mode-preserving sourceは**KEEP / selected limited subset**。
  general `ptr@field` location-token/sourceやimplicit deref、general
  ref-base field/loan、future module-private accessは**DEFER**。
  DI-001の`@`/`::`/`.` separationは**KEEP**。
  DI-006のfinal unified loan spellingは**DEFER**、
  DI-009のexact allocated H authority/lifecycleは**KEEP**。
- **No-foreclosure:** H/link-only root ref projectionはlater named-module visibility、
  general ref projectionやptr location projection、receiver `.`/
  final loan spelling、other nominal/generic typeを決めない。
  scoped root refのpermissionからwriteを増幅しないことは今後も不変。
- **出典:** [Issue #176](https://github.com/wakairo/NewLang_Compiler/issues/176)、
  `NewLang_v0_module_private_receiver_surface_breaktest.md`、
  `NewLang_v0_surface_Draft1.md`、[Issue #153](https://github.com/wakairo/NewLang_Compiler/issues/153)、
  Draft17.24 §10.1/§17.1、[Issue #175](https://github.com/wakairo/NewLang_Compiler/issues/175)。
  旧`NewLang_M9`全文への独立アクセスは未確認であり、網羅調査したと主張しない。

### DI-011 — ordinary non-generic known-call typed-owner applicability (Issue #194; ADOPTED / BOUNDED)

- **検索語:** ordinary fn definition time, inferred caller requirement, §13.5c, §18.1, §20.4, §24.1b, root/backing/domain, typed EndRoot, release, hidden obligation
- **旧案・evidence class:** non-normative `NewLang_v0_surface_Draft1.md` / `Draft1_1.md` §17 ordinary named/nonCopy calls and §21–22 explicit `unchecked` / `requires fn` localized human obligations; experimental `NewLang_FrontEnd_M0_REPORT.md` implemented ordinary calls but explicitly excluded Allocation/LifetimeDomain/destroy; historic Draft13/17 generic dependent-call symbolic/summary work and current Draft17.26 §13.5c are **not** direct ordinary typed-release admission. Current §24.1b infers caller `RawDefined` obligations solely for raw-byte applicability, which is not typed owner authority.
- **Gap found:** [P #193 HOLD](https://github.com/wakairo/NewLang_Compiler/issues/193#issuecomment-6058459442) and [independent Coordination HOLD](https://github.com/wakairo/NewLang_Compiler/issues/193#issuecomment-6058535724): independent nongeneric definition checker cannot assume uncorrelated formal `ptr<H>`, `Allocation`, `LifetimeDomain` originate from the same live typed H root/BackingRegion/domain. Same-typed wrong calls must reject before backend; existing §§13.5c/18.1 do not explicitly decide whether symbolic inferred typed lifecycle obligations are admissible.
- **Decision / adopted:** [Issue #194](https://github.com/wakairo/NewLang_Compiler/issues/194), canonical **Draft17.27 §18.1a**. **KEEP** independent definition-time structural/scope/nonCopy exit checking, no forged R/O/D assumptions, §13.5c known call substitution/post-state, §14.5 D identity transfer, §20.4 no hidden human-proof, DI-009/010 unique full-R explicit lifecycle and DI-001/007 mode/field distinctions. **INTENTIONALLY CLARIFY** one *closed* ordinary non-generic same-unit known direct receiver (exact `ptr<H>,Allocation,LifetimeDomain` / `unit`, no extra allocation) by recording precisely inferred relational obligations at definition and requiring compiler evidence at **every** actual caller before admitting effects/consume; incompatible or Unknown triples reject. This is conditional definition proof, **not** accepting only a favorable call or turning a signature into owner grant.
- **Why bounded:** type-only/host-granted relation would make mismatched `ptr_h,A_t,D_t`, `ptr_t,A_h,D_t`, `ptr_t,A_t,D_h` unsound. Inferred obligations are compile-time proof conditions, not human assurance. Core semantic delta 0; caller/callee H root, BackingRegion and D are preserved, full raw only recovered after EndRoot, first/second failure path retains zero/one cleanup.
- **DEFER / no-foreclosure:** general inferred typed-owner contract for arbitrary functions, `requires fn` as default, new `OwnedNode`, user-visible effects/lifetimes, generalized contracts, indirect/recursive/escaping calls, separate compilation, 3+ roots, general allocator/FFI, auto-release, owner-edge policy, modules/private and final loan syntax DI-002/006. §24.1b raw byte facts remain distinct.
- **Status:** **ADOPTED / BOUNDED**; [PR #195 independent Coordination ACCEPT](https://github.com/wakairo/NewLang_Compiler/pull/195#issuecomment-6058758846), merged as `90bfaca797e55edbcd6ecd0b26383929c25d8605`. Draft17.27 §18.1a is canonical; [#193 pre-backend P resumption](https://github.com/wakairo/NewLang_Compiler/issues/193#issuecomment-6058786761) is authorized. This status does not claim production acceptance or cross-frame native evidence. Old `NewLang_M9` conversation not exhaustively recovered.

### DI-012 — live detached H tail nonCopy RETURN carrier (Issue #203; ADOPTED / BOUNDED)

- **検索語:** live detached tail, LiveTail, ordinary nonCopy function result, typed-root/Allocation/LifetimeDomain return, source-shaped owner carrier, §18.1b, exact R/O/D identity, no hidden human proof
- **Canonical precursor (normative-current):** Draft17.27 §§3.1–3.4, 10–14, 13.5c, 14.5, 16.1/16.2, 18.1a/18.2/18.5/18.6/18.8, 20.4, 26–27 permit nonCopy authority value transfer/ordinary result, preserve governing D/value-owned R identity, require independent known-call source proof, but §18.1a's exactly-three-arg `unit` terminal callee **frees** live tail. No current closed source returns its STILL LIVE O_t/R_t/D_t/A_t from a function as a complete owner obligation. [#198 M no-foreclosure audit](https://github.com/wakairo/NewLang_Compiler/issues/198#issuecomment-6059858330) identified high C-replacement composability pressure.
- **Historical evidence (experimental/non-normative):** `NewLang_v0_surface_Draft1.md`, `NewLang_v0_surface_Draft1_1.md` present nonCopy function argument/result, nominal aggregate whole construction/destructuring, success-only heap-owning manual cleanup, localized `requires fn`/`unchecked`. `NewLang_v0_module_private_receiver_surface_breaktest.md` and `NewLang_FrontEnd_M0_REPORT.md` include ordinary/receiver syntax experiments; early M0 explicitly excluded Allocation/LifetimeDomain/destroy. DI-008 `consume_array` whole-owner decompose is an analogue, not a correlated live-root carrier. These old experiments do NOT make the new return source already valid. Complete old `NewLang_M9` thread not exhaustively audited.
- **Options adjudicated (Gate C):** **A existing nominal/return only — NOT SELECTED**, because `OneBacking` pairs Allocation with *raw Storage* and cannot represent live occupied H; no general three-field nominal declaration source or machine-proved return correlation for arbitrary triples is currently selected. Returning `ptr<H>` alone loses A/D; multi-result `let (a,b,...)` is NOT a general tuple result. **B narrowly targeted source/correlation — SELECTED AS CANDIDATE**: compiler-known monomorphic `LiveTail` triple (ptr<H>, original Allocation, original LifetimeDomain); independently conditional known ordinary producer `fn detach_and_return_tail(head_link:ref<write,Option<ptr<H>>>,p,a,d)->LiveTail` only in the same two-H one-unit closed source; every actual known direct producer call proves §18.1a O_t/R_t/D_t source-origin predicates **and** a distinct live H_h/R_h/D_h-scoped ref<write,Option<ptr<H>>> with exact current Some(p) contents; the producer itself replaces that head link with None before returning the still-live tail; construction, nonCopy return, whole destructure preserve same *existing* O/R/D and never manufacture raw or implicit free; optional D-scoped read and original §18.1a terminal consumer thereafter. **C callback/continuation/out-parameter — DEFER**, as it either fails actual by-value return or needs broader callback/placement/owner API and extra scope obligations. **D HOLD — not selected at M hypothesis level** because no concrete core invariant contradiction identified within selected strict applicability; independent Coord may BLOCK.
- **KEEP:** unique backing/nonalias (§3.1), source-origin-only Allocation and full raw after EndRoot (§3.2), root vs semantic value *placement* distinction (§18.6), same domain identity under move (§14.5), nonCopy/NonDiscardable whole aggregates (§16.1/16.2), body-sensitive caller/post-state (§13.5c/18.7/18.8), independent definition/check of all calls and §20.4 no human-proof, DI-009/010/011 and DI-001/007 explicit ptr/ref vs ownership. **INTENTIONALLY EXTEND SOURCE ONLY** by one specific H-bound `LiveTail` known nominal construction + producer-performed head-link detach + result + caller whole destructure path; preserve immutable core memory/authority laws.
- **False progress and adversarial oracle:** same-type `p_h,A_t,D_t`, `p_t,A_h,D_t`, `p_t,A_t,D_h`, stale/ended root, active D_t loan, phantom None, duplicate/drop/partial-move A/D, result with only Copy ptr, using current live Storage simultaneously, may-only/Unknown matched relation must reject. Positive requires an actual checked head-link Some(ptr_t)->None transition **inside the producer**, result independence from head loan scope, and O_t remain live *after actual return*, A_t/D_t original singleton nonCopy, later receiver performs one matched EndRoot/erase/full Storage/finalize/free, head independent, 0/1/2 failure worlds unchanged. No P/native evidence claimed from this design.
- **DEFER / no-foreclosure:** source-defined generic owner/result type, arbitrary nested owning aggregates, Vec, reference-versus-owning child policy, third/unbounded H, multi-hop forwarding, indirect/foreign call, modules/separate compilation/ABI, external aliased backing, general allocator/FFI, RAII, source-visible lifetimes/effects, concurrency, cJSON benchmark. This H-specific value package is not a prescribed permanent `Owner<T>` API and does not infer ownership from ptr/link.
- **Status:** **ADOPTED / BOUNDED** — Draft17.28 §18.1b, [PR #207 independent Coordination ACCEPT](https://github.com/wakairo/NewLang_Compiler/pull/207#issuecomment-6062271098), merged as `e6248e8389a8d9f86039f4d3cd5c7e18d1421e02`. This status records normative source adoption only; production admission/native evidence and downstream authorization remain separate (Track P source gate: Issue #208).

### DI-013 — bounded post-return durable LiveTail custody through caller Option (Issue #214; ADOPTED / BOUNDED)

- **検索語:** LiveTail, Option<LiveTail>, durable nonCopy custody, recipient_adopt, source-proven current None, nonDiscardable Option, known direct call, consuming match exception, same original O/R/D, §18.1c
- **Canonical current basis:** Draft17.28 §§3.1–3.4/13.5c/14.5/16.1–3/17.4/18.1a–b/18.2/18.5–8/20.4/26–27. Draft17.28 §18.1b proves one matched *still live* H_t's original A_t/D_t/p_t result and then a terminal receiver, but source-selects NO distinct nonterminal adopter depositing the whole original nonCopy package into caller-owned Option. `Option<LiveTail>` is statically nonCopy/nonDiscardable even at None; `store` or dropping `replace`'s old None cannot be quietly declared safe.
- **Historical Gate B evidence classes:** DI-001 (representation/operator split), DI-006 (final loan spelling deferred), DI-007/010 (mode-preserving ref field, no ptr deref/authority amplification), DI-008 (`consume_array` whole-value obligation analogue, *not* sum owner solution), DI-009 (exact two fallible H/explicit 0–2 cleanup), DI-011 (independent symbolic known call proof), DI-012 (original live-tail carrier and no general owner contract). `NewLang_v0_surface_Draft1.md` / `Draft1_1.md` experimentally sketch general nonCopy functions/whole aggregates and earlier loan/Option; `NewLang_v0_module_private_receiver_surface_breaktest.md` and `NewLang_FrontEnd_M0_REPORT.md` are experimental module/ref/receiver syntax without Allocation/LifetimeDomain/destroy. None normatively admits this custody route. Full old M9 thread not exhaustively audited.
- **Alternatives & Gate C selection:** **A existing source alone: NOT ADMITTED**, since §18.1b only allows its producer, direct caller whole destructure and terminal release, not `Option<LiveTail>::Some(packet)` placement, local `loan_write(custody)` and later Some extraction. `replace` gives back a nonDiscardable old sum; even source-provably None cannot simply be dropped or consumed by a nonexhaustive one-arm match under §26.11. **B selected PROPOSED bounded:** one ordinary monomorphic known-direct `recipient_adopt(ref<write,Option<LiveTail>>,LiveTail)->unit`, exact caller-owned ordinary local `custody` and whole Option replace/extract/consume, same original H_t A/D/provenance; *two exact statically-proven-None consuming one-arm match sites* (recipient displaced None, caller empty local), accepted only under independent conditional definition-time and EVERY actual call/current-state proof. No runtime free in adopter, no implicit drop; earlier `Some` occupancy REJECT. **C alternative exhaustive Some-release arm:** introduces unnecessary extra recipient free path/terminal call; even if caller states None it broadens behavior, violates the clean nonterminal actor experiment. **D general owner/Drop/effect/RAII/Result:** DEFER, not needed for two-H success+pre-consume refusal. **HOLD:** if exact source proof for conditional current sink None or value-owned O/R/D through sum-payload move cannot be maintained, reject rather than mint privileges.
- **KEEP:** §3 distinct R and unique A/typed root conservation; §14.5 original nonCopy D identity; §18.6 value/placement distinction and non-escaping scoped refs; §17.4 current-value Change/Reset/old-result; §26 static nonDiscardable and Some payload occurrence/new identity; §13.5c body-sensitive alias-safe caller post-state, §20.4 no human proof. **INTENTIONALLY EXTEND, source only:** this one caller local `Option<LiveTail>`, one actual recipient whose call is conditionally admitted with sink current None & original proven carrier, two exact None-only matches with source-proven unreachable Some, and one extraction/terminal route. **DEFER:** third H, 3-field H, generic owner/container, nonlocal/heap custody, arbitrary runtime fallible adopter/post-consume rollback, implicit cleanup, general None-exhaustiveness rule, new owner traits/effects, FFI/ABI, modules, concurrency, cJSON port.
- **Safety oracle:** wrong type-compatible original p/A/D; old sink Some or may-Some; duplicated/lost nonCopy A/D; `store` / dropped old nonDiscardable Option; `Some(_)` hiding original owner; omitted Some arm without proven None; stale payload occurrence or surviving scoped ref; alias/may-state invalidating None; receiver after adoption at donor; false first/second None grant; post-consume refusal returning bool. Each REJECT rather than assuming runtime owner mint, hidden destructor, C helper or noalias. Success gives producer→recipient→caller-owned Some→recipient returns→caller extracts original owner→terminal frees once; first-NULL 0, second-NULL head-only 1, both-Some exactly original tail/head 2.
- **Status:** **ADOPTED / BOUNDED** — Draft17.29 §18.1c was independently **ACCEPTED** in [PR #215 Coordination review](https://github.com/wakairo/NewLang_Compiler/pull/215#issuecomment-6071900405) and merged as Compiler main `e7db9e986bcabc2095c7e6371b4e30025a9c497f`. At this decision's adoption, `CURRENT_SPEC.md` selected Draft17.29 (it now selects Draft17.30 via PR #235). This entry records the historical **normative source selection only**, not implementation/native proof; subsequent P/F/R acceptance is documented in its own Issues/PRs, and this decision did not authorize five-root cJSON.

### DI-014 — five original H roots + three independent fixed pointer fields (Issue #234; ADOPTED / BOUNDED)

- **検索語:** five heap roots, five nested fallible H allocation, cJSON substrate, three fixed recursive fields, next prev child, first-child prev tail shortcut, ref@field, ProjectionId, exact R/O/D/A, conditional occurrence, 0..5 fail path, Draft17.30 §3.2b.
- **Canonical precursor / normative-current:** Draft17.29 §§3.1–3.4,10–14,16.3,17.1/17.4,18,26–27; §3.2's source admits exactly two statically nested same-H fallible sites, §16.3 only one `Option<ptr<H>>` committed link plus u8, §17.1 only that link from a correctly loaned H root. The current core already conserves arbitrary distinguishable disjoint live BackingRegion/Allocation/Domain and per-field current-value/occurrence identity; it does not source-authorize third/fourth/fifth allocation or second/third fixed pointer field.
- **Frozen V/product input (not normative source):** [V #212 Coordination ACCEPT](https://github.com/wakairo/NewLang_Compiler/issues/212#issuecomment-6071511097), [M #213 feasibility](https://github.com/wakairo/NewLang_Compiler/issues/213#issuecomment-6071645016), [V #231 Coordination ACCEPT](https://github.com/wakairo/NewLang_Compiler/issues/231#issuecomment-6076739900), upstream immutable cJSON `6d9f2443ab071f86e5d9b43025a40929ec41c46c`; preserve five ORIGINAL simultaneous heap H (`src,A,B,C,dst`), three fields, `A.prev=C` tail shortcut, six Some links and empty `dst.child`, future distinct middle-B detach/adoption, frozen North Star >=5/6 / zero per-hop unchecked / B1–B8 / human burden. Native [P #229](https://github.com/wakairo/NewLang_Compiler/pull/229) and independent [R #230](https://github.com/wakairo/NewLang_Compiler/issues/230) are real **two H** evidence only; no five-root native proof and no authority to execute other tracks.
- **Historical Gate B evidence classes:** `normative-current` DI-009 (two nested allocation/source failure worlds), DI-010 (scoped explicit D root reloan and mode-preserving one link), DI-011/012/013 (known-call/LiveTail/recipient *two H only*), DI-001/007 (split `@` projection from `.` receiver and `::` sum), DI-006 (final loan spelling deferred). `historically-normative` Draft17.21 one H completion, Draft17.22 source punctuation/Issue #150/PR #151, Draft17.23/25 bounded field modes, Draft17.26 two static sites. `experimental` `NewLang_v0_surface_Draft1.md` / `_1_1.md` wider typed aggregate/allocator/loan sketches, `NewLang_v0_module_private_receiver_surface_breaktest.md` wider mode-preserving `ref@field`/private projection, `NewLang_FrontEnd_M0_REPORT.md` prior module/field prototype **without** Allocation/Domain/typed destroy. No old experiment or full chat is treated as automatically normative. Old full M9 transcript not exhaustively reviewed.
- **Gate C alternatives and adjudication:** **A INTENTIONALLY EXTEND SOURCE ONLY — ADOPTED / BOUNDED**: the existing at-most-one completed H category gets ONE exact alternative `Node{next,prev,child:Option<ptr<Node>>,payload:u8}` with three independently identified fixed sibling subobjects; the closed `fn main()->unit` 5-site strictly nested known same-H `try_allocate_one` shape admits exactly 0..5 original grants, all failures released; mode-preserving `ref_name@next/@prev/@child` and exact field-specific read/replace reuse current primitive semantics, *not* general member/ptr dereference. Affects source/AST field registration, opaque ProjectionId uniqueness, world-qualified R/O/D/A, §13 Change/Reset/occurrence, checker precision and later codegen; no core-lifetime, allocator authority or noalias delta. **B DEFER** existing two roots/one link plus raw/general allocator/typed pointer spoof, host C fake fields, runtime registry or per-hop unchecked: cannot supply source-faithful five originals/three distinct typed places or satisfy frozen product test. **C DEFER** unbounded general allocation, general recursive aggregate/field selection, owner graphs, general ABI/FFI, RAII, callback/concurrency, middle-B detach/recipient, whole cJSON port. **D HOLD** only if independent review finds a concrete R/O/D nonalias or occurrence/loan contradiction; no such core contradiction established in this bounded M candidate.
- **KEEP:** §3.1 disjoint live region identity and unique nonCopy A/Storage; typed whole H roots/lifetimes; §10.1 proper current H/provenance/access/identical governing D on ref_from_ptr; §11 ordinary nonexclusive `ref<write>`; §13.5a/b Change/Reset using distinct field place and sibling alias facts; §16.3 transactional nominal completion; §17.4 same-incarnation replace and Copy old return; §26 Some occurrence replacement; §18/§27 nonCopy obligation and branch joins. Copy `ptr<H>` has persistent provenance but neither deref nor release authority nor lifetime blocker. **NO new core memory semantics.**
- **Safety oracle / negative conditions:** sixth site or extra field source reject; double/overlapping R and A clone reject; different H root supplied with wrong D, wrong A, stale/ended O, wrong field name or ptr-based projection reject; `prev` and `next` must not share ProjectionId; outgoing occurrence-dependent ref across whole field replace rejected, copied ptr alone may remain; live root-scoped ref cannot survive EndRoot; missing cleanup on allocation failure or nonCopy source reuse rejected; a wrong cJSON tail shortcut is **library-policy failure**, not intrinsic memory unsoundness.
- **New source witness:** Draft17.30 §3.2b has one complete full `fn main()` with exactly five syntactic sites, exactly six owner-neutral scoped link writes creating `src.child=A,A.prev=C,A.next=B,B.prev=A,B.next=C,C.prev=B,dst.child=None`, followed by independent original matched explicit 5 frees, and all five NULL positions with 0,1,2,3,4 cleanup. No B detach/adopt, no observed native execution, no change to frozen product scoring or tests.
- **Status:** **ADOPTED / BOUNDED** — Draft17.30 §3.2b independently [ACCEPTED in PR #235](https://github.com/wakairo/NewLang_Compiler/pull/235#issuecomment-6077029075) and merged as Compiler main `300508324c0428e5cae4195e493399787ed09445`. `CURRENT_SPEC.md` now selects Draft17.30; this records normative source selection only, not five-root production/native acceptance, nor any P/F/R/V/Q task launch. No generic H roots/field extension selected for other source profiles.

## 3. 欠落・更新・accessibilityの扱い

初回indexはIssue #153の**限定的な監査**から作成したもので、
旧チャット `NewLang_M9` 全文を網羅したものではない。
旧artifactの一部はProject Library/会話にのみ残り、リポジトリにraw copyが無い。
したがってリンク切れ・資料未アクセスは根拠なし/旧案不存在を意味しない。

新たな旧案が分かったら同じIssue/PRで根拠を示してIDを追加する。
関連design decisionを行うたび、本ledgerの該当IDを
**KEEP / INTENTIONALLY REPLACE / DEFER** のどれにするかを
[設計判断手順](NewLang_Design_Decision_Procedure.md) に従って記録する。

ledgerのstatusが古い・不明な場合は`main`のcanonical Draftへ戻って照合する。
台帳の誤りを仕様変更で修復せず、まず台帳自体を訂正する。

## 4. Subsequent bounded source selections — authority is CURRENT_SPEC

### DI-016 — one original Option-backed Array4 explicit positional constructor (Issue #530 / C #532)

- **Status by authority:** **SELECTED / BOUNDED** only in a branch or canonical `main` whose `CURRENT_SPEC.md` actually points to `NewLang_v0_spec_Draft17_32.md`; otherwise this is a **PROPOSED (unmerged)** source candidate. The pre-existing [M DRAFT PR #531](https://github.com/wakairo/NewLang_Compiler/pull/531) preserves the historical draft, but is itself nonnormative. Coordination [source-candidate Gate E review](https://github.com/wakairo/NewLang_Compiler/pull/531#pullrequestreview-5548093582) accepted the bounded design **without** merging PR531. [Issue #532](https://github.com/wakairo/NewLang_Compiler/issues/532) is the separate normative full-Draft selection proposal and must undergo independent review before the main pointer changes.
- **Authority and scope:** Draft17.30 §§25.1–2a/26.3–7/18.6 preserved. New bounded source eligible only for concrete `Option<u8>::None`, `Array<Option<u8>,4>`, exactly four left-to-right separate typed `None` initializers and one lexical original Array root/four fixed initialized current Option child places. Concrete structural built-in type identity; target `sizeof(Option<u8>)` stride in one contiguous actual Array object, not four independent roots or C fields.
- **Gate B/C and disposition:** **KEEP** DI-001 `::` sum vs `@` field punctuation, DI-008 whole Array consumption and canonical structural place laws. **DEFER** DI-002 defining-module privacy, DI-005 general user generic primary/monomorphization, DI-006/007 arbitrary ref/ptr/index source and whole consume spelling. **INTENTIONALLY REPLACE: NONE** of previous core semantics. Explicit ordered positional construction is selected in this bounded proposal over type-directed `all_none`; the latter remains a future possible specialization. Historical M #499/#513 Array SOURCE barriers and V #528/M #529 Ring4 value design remain evidence, not accepted compiler proofs. Separate PR #273 Draft17.31/DI-015 remains unmerged and is **not** included in Draft17.32.
- **Original authority / nonCopy no-foreclosure:** one final lexical root, four typed dependent indexed fixed child ProjectionIds and current `None` facts, no new explicit A/D/Storage/child roots, no zero-filled `None` representation claim. Future `Array<Option<OwnedFrame>,4>` is nonCopy/nonDiscardable even in None, with original Frame owner refund/consumption and all-None terminal settlement to be independently selected. No indexed element projection/read, `i=4` bound, Ring head/len, safe caller API, `unchecked`, FFI or Product GO from this source rule.
- **Gate E and implementation costs:** parseable three/five or wrong-typed initializer vector must reach **semantic** arity/type/constructor refusal, not stop only at unsupported parse. Compiler source→public checked-owned must attest one root/four dependent current typed places and real physical carrier; no test-side forged root. If actual first producer requires general user generic/traits/monomorphizer, indexed ref projection, new raw owner/claim authority or implicit nonCopy cleanup, **HOLD Production**, preserve original design constraints, and return to Coordination. Source rule selection is not SOURCE/CHECK/OWNED/C17/NATIVE or human audit-locality PASS.

### DI-017 — name-independent exact two-u8 nominal direct-field source (Issue #673; ADOPTED / BOUNDED when Draft17.33 selected)

- **検索語:** name-independent nominal fields, two-u8 Copy, field eligibility, declaration index, Pair, PacketStamp, RouteStamp, Other fragment, source-issued child, audit locality.
- **歴史 (normative-current before candidate):** Draft17.20/Issue #128はNorth Star実験のため`Pair {left:u8,right:u8}`のbounded `local.field` read/loanを選択し、core field semanticsは変更しなかった。Draft17.22/Issue #150/DI-001で`local@field`、sum `::`と`.`予約へ変更、Draft17.23はこれと別にcompleted H committed-linkだけを追加。Draft17.32の§16.1/17.1もPair-only source eligibilityを保持する。これは他のnominalが構造的にunsafeと証明されたことを意味しない。
- **今回の実験証拠 (not normative):** M #669がbounded Bを条件付き推奨。P #670の真のユーザー風二sourceはFIELD-PROFILEで先に拒否、旧Otherの二つの負oracleを発見。Cの認可したP #671 / DRAFT PR #672 fixed `7189475f6aec9e7ccaa1edda4db3ebf6b9b58665`は元の凍結/旧証拠を保存し、明示的な二oracle migrationを経て、`PacketStamp`と逆宣言順`RouteStamp`の登録source→owned→usual CLI C17/native、old/new Copy/sibling/real physical identity、OOM/rollback/sanitizerの**P-owned finite candidate** PASS。独立R一般provenance/integrityやP #671時点ではindex1 write、ordinary-safe API、Product GOは未成立。独立R #675はoriginal-root index0/1 strict C17/nativeと5種のsource負例を有限に確認し、元BLIND/修復/失敗の証拠を保存したが、一般issuer-integrityとordinary-safe API・Product GOはなお未成立。R #655 G3不完了／#668 Slot D未検証の履歴を保持。
- **本Issueの設計選択:** **ADOPTED / BOUNDED on branches selecting Draft17.33 via CURRENT_SPEC** §16.1/17.1が、Pairの名前/labels限定だけを「complete nonrecursive ordinary exact two-core-u8 nominal, unique labels, derived Copy+Discardable, original current direct local」に置換し、両declared fieldsをnominal TypeId+declaration indexで選択する。registered bodyと適法なsource fragmentへ同じsource選択を適用。Copy read、scoped ordinary nonexclusive write ref、root/child currentness/ValueFact/Change、old Copy、disjoint siblingは既存semanticsを**KEEP**。same-layout foreign nominalへのstructural conversionは選ばない。§17.23のH committed-link、Array4、ptr/ref-base等の別source profileも維持する。
- **KEEP/INTENTIONALLY REPLACE/DEFER:** KEEP DI-001 `@`/`::`/reserved dot、DI-006 exactly-once scoped loan、DI-007 opaque typed projectionとstability/Change、original root/child/incarnation/dependencies/§17.4。INTENTIONALLY REPLACEは**Draft17.33をCURRENT_SPECが選択する場合に限って**Pair-source名/label whitelistのみ（core semantic delta zero）。DEFER DI-002 module/private field/representation+public/transparent escape、一般field/loan/member/ptr-ref projection、nested/nonCopy/owner、general public proof/backend/ABI、general library API。§28.6のfuture same-policy visibility for field read/write and named construction/destructureを維持。
- **Value / stop:** Sourceの自然なラベル採用はCAPABILITYであり、UB-prevention audit localityのauthor+ordinary-safe caller human obligationの改善は未測定。v0 one visibility domainの合法field writerはprivate invariantを自動保護しない。新たなissuer/large proof architecture、wrong origin/field/ValueFact/escape、rollbacksや同型nominal confusionが出ればCへSTOP。Draft17.33の選択はこの限定source規則だけを採用し、Production一般coverage/独立Fのsoundness・Product GOを自動認定しない。[Issue #673](https://github.com/wakairo/NewLang_Compiler/issues/673)にCのレビュー/採否を戻す。

### DI-018 — exactly one one-link recursive H plus one two-u8 Copy T in a single source unit (Issue #749; **ADOPTED / BOUNDED when Draft17.34 selected**)

- **Status / authority:** **ADOPTED / BOUNDED only on branches where CURRENT_SPEC selects Draft17.34**, after [M #747 read-only](https://github.com/wakairo/NewLang_Compiler/issues/747#issuecomment-6353754862), [C Gate A–C ACCEPT](https://github.com/wakairo/NewLang_Compiler/issues/747#issuecomment-6353817753), [M #749 Draft candidate](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354014024), and [Coordination independent Gate E ACCEPT](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354167119). Previously, main selecting Draft17.33 did **not** admit this mixed unit. This ledger entry is a historical index, never independent normative source authority. **This adoption is SOURCE ONLY; ordinary mixed parser/CHECK/issued proof/C17/native are NOT YET SUPPORTED or measured.**
- **Historical Gate B/C:** **KEEP** DI-001 source `@` vs `::` and DI-006/007 loan/scoped projection; historically Draft17.20 Pair-only nominal field, Draft17.21 §16.3 at-most-one completed H, Draft17.23 committed link, Draft17.26 same-H two heap original allocations, Draft17.27–29/DI-009–013 typed H receiver/LiveTail nonCopy return and allocation-failure cleanup, DI-014 distinct bounded five-root/three-link source, Draft17.33/DI-017 a single exact nonrecursive two-u8 T's declared-index field Copy read/write. No core/issuer/legal access rule is replaced.
- **Reason for candidate:** [P #746 frozen evidence](https://github.com/wakairo/NewLang_Compiler/issues/746#issuecomment-6343117293) has two independently authored H+T same-unit source families refused by parser `AVS-DECL-PROFILE` at the second `struct`, both declaration orders; neither checked-owned/C17 nor native was reached. M #747 found that individual H and T source eligibility does NOT explicitly select their coexistence while no semantic contradiction was shown. It would be incorrect to turn an implementation guard into a source-law prohibition or delete it without §4.2 source approval.
- **INTENTIONALLY EXTEND SOURCE ONLY when Draft17.34 selected:** one completed single-link self-recursive H nominal and one separately complete name-independent exactly-two-u8 Copy+Discardable T nominal, either declaration order, with bounded existing `fn` before/between/after and original known-direct body/call checks, in **one physical input and same one semantic unit only**. Two heap originals are instances of the one H nominal; two lexical Copy originals are instances of the one T nominal. Exact nominal identity, self-target, declared field-index identity, original currentness/Copy/Change and typed Allocation/Domain/nonCopy transfer stay mandatory. §18.1 general compilation-unit grammar is NOT opened; existing H 3-link/five-root-only-main remains separate.
- **DEFER / independent review:** not two H declarations, not two distinct T declarations, general multi-nominal/other-unit code or ABI/FFI, module privacy, generalized H/owner/effect/CFG, broad Array/traits/generics, new memory authority or public safe library. Gate E Coordination independently compared old Drafts/DI and exact two declaration orders/interposed `fn` ([review](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354167119)); preserve original P746 SHA/error and no old oracle revision. Only after normative adoption may C authorize P parser/transaction Stage1 and independently authenticated dual-issuer/backend Stage2, then scoped BLIND R if trust boundary widens. Product audit-locality §1.1 and Product GO remain unmeasured/PAUSED.

### DI-019 — C332 narrowly scoped H original scalar-u8 payload read source (Issue #1267, **ADOPTED / BOUNDED when CURRENT_SPEC selects Draft17.35**)

- **Status/authority:** **ADOPTED / BOUNDED solely on branches whose CURRENT_SPEC explicitly points to `docs/reference/NewLang_v0_spec_Draft17_35.md`** after [Coordination C340 independent Gate E](https://github.com/wakairo/NewLang_Compiler/pull/1270#issuecomment-6731727909). Earlier Compiler/main `1d14834d77fbef6a6dd5fdd865ce67a3fb1327ed` selected Draft17.34 and did not admit this scalar source; [M #1267 INITIAL Gate A–C](https://github.com/wakairo/NewLang_Compiler/issues/1267#issuecomment-6731167438) and original PROPOSED first commit `e15b18b3d61e06b29ece32c550507fbb7c8f710f` remain historical evidence. The source selector supplies **no** Production P/Lean/owned/native/CI implementation capability or Product GO.
- **Historical Gate B:** **KEEP** DI-001 source punctuation `@` vs `::`; DI-006 existing lexical scope/nonescape and deferred general loan spelling; DI-007 experimental mode-preserving ref field idea but general ref/ptr source deferred; DI-009 exact original H root/BackingRegion/Allocation/Domain and H0/1/2 refunds; DI-010 already adopted correct same-D root `ref_from_ptr(read,p,stable)` and committed `r@link` without read→write; DI-014 separate old five-root/three-link; DI-017 true two-u8 T current; DI-018 one completed H+one T same unit. Full historic Draft17.25 §17.1 committed-link-only rejection of payload stays normative on current main.
- **M393 historical HOLD preserved:** [M393 FINAL](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138319527) in Draft17.30 proposed a fourth-field scalar read conceptually for five roots; [Coordination HOLD](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138373666) rejected engineering investment on P392's unused discarded byte and unproven owned/C17, heavy cleanup/proof cost. **No repeal or retroactive adoption of that five-root idea.** New P1263 [source-law STOP/frozen causal H-byte→T policy](https://github.com/wakairo/NewLang_Compiler/issues/1263#issuecomment-6730741184) is a meaningfully different prospective original-H-to-user-T operation, but actual compiler/native NOT_RUN and [V1264](https://github.com/wakairo/NewLang_Compiler/issues/1264#issuecomment-6730718867) still reports external need/author+ordinary-safe caller C baseline burden **UNMEASURED**.
- **Gate C source delta:** **INTENTIONALLY EXTEND SOURCE-ADMISSION ONLY** in Draft17.34 §16.3.8 exact one completed one-link H+exact two-u8 T single unit/two H fallible sites. A live authentic ordinary lexical `r:ref<read,H>` with the proper actual original H root, governing D stability/loan/scope/read permission and current incarnation may form the declared second fixed-u8 H payload field projection `r@field`, typed `ref<read,u8>`, and `read(r@field):u8` Copy of **real current value package**. Field label is actual declared name, not hardcoded `payload`. Currentness/hidden deps/scope, same root/child/ProjectionId, no Change/Reset/owner/new authority, all H0/1/2 cleanup retained. **REPLACE no core law.**
- **DEFER/no-foreclosure:** B genuine `front@link→Some(back_ptr)` must independently show live original back, correct own D_back/read ref; Some(ptr) grants no owner/lifetime/membership, so not a special source entitlement. Five-root fourth field, generalized ref/ptr or direct H local field source, write payload, owner mint, implicit pointer deref/graph traversal, arbitrary heap layout/ABI, unknown→known scalar, general CFG/RAII/modules remain excluded. Existing link change/Occurrence/C17 control unchanged.
- **Negative/STOP/value:** wrong D/ended H/stale incarnation/read→write/loan escape/missing refund => semantic reject when actual violation; unknown provenance/current => precision fail closed; foreign field/ptr-base/general expression => source unsupported. A later P must separately prove a real source-owned/independently validating read-only ref/Copied current/branch/owner carrier and failure rollback before native. If >one broad trusted surface, wrong original, new issuer/ABI/heap semantics or unsafe publicity is needed, **STOP C**. Product Strategy §1.1 human UB-prevention audit/re-audit dependency closure vs matched well-factored C remains UNMEASURED, Product GO #624 PAUSED/H1 #268 HOLD.


### DI-020 — five-H all-live last-C unlink: three source Changes (Issue #1383; **ADOPTED / BOUNDED when CURRENT_SPEC selects Draft17.36**)

- **Authority / classification:** **ADOPTED / BOUNDED only on branches whose CURRENT_SPEC selects Draft17.36**, after [C760 independent Gate E](https://github.com/wakairo/NewLang_Compiler/pull/1385#pullrequestreview-5885095370).
  [M #1383 C748 frozen Gates A–C INITIAL](https://github.com/wakairo/NewLang_Compiler/issues/1383#issuecomment-6840924461)
  preceded its candidate. Historical proposal-base Compiler/main `bf4abd3e1b5a2eb4cfe9eb5eee194d893e58762d`
  selected Draft17.35. The exact source selection is now in Draft17.36 §3.2b.6, and the explicit
  CURRENT_SPEC selector is required for adoption; unmerged proposals and old compiler CI are not adoption.
  [F1384 independent bounded F1](https://github.com/wakairo/NewLang_Compiler/issues/1384#issuecomment-6841628672)
  identified no material source-law blocker, disclosed plan-level exposure, and requested the typed H/raw
  Storage wording clarification, which C applied before selection. No new nine-Change compiler/owned/native
  execution or Product GO was implied by Gate E.
- **Gate A/B — current and historical KEEP:** Draft17.35 §3.2b/DI-014 already selects one completed
  five-original H with three independent `next/prev/child` fixed places, exactly six original setup Changes
  and 0–5 explicit releases. **KEEP** DI-009 original R/O/Allocation/Storage/Domain, DI-010 correct D-scoped
  mode-preserving H ref/projection, §13.5/§17.4/§26.7 true per-field Change+Reset, DI-011–013 two-H-only known
  owner/LiveTail/custody (not five-H), DI-001/006/007 punctuation/older experimental ref and Deferred final
  loan. **KEEP HOLD**
  [M393 five-H fourth-`@payload` read](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138373666);
  DI-019's later two-H scalar read does not enable it.
  [M1381](https://github.com/wakairo/NewLang_Compiler/issues/1381#issuecomment-6840372512) one extra all-live
  Change was core-plausible, but
  [C747](https://github.com/wakairo/NewLang_Compiler/issues/1381#issuecomment-6840489135) deferred its
  no-op/policy-wrong standalone variant.
  [P1382](https://github.com/wakairo/NewLang_Compiler/issues/1382#issuecomment-6840274114) found six-bound
  CHECK/captured-owned/C17 code; static evidence, not source-law authority or new-source execution.
- **Gate C — INTENTIONALLY EXTEND SOURCE ONLY (when selected):** Preserve the old full six-Change source. Add one
  **separate exact all-five-success source variant**: while all original H roots and A/D remain live, after
  those six Changes and before any original EndRoot, source performs exactly three newly scoped genuine link
  Changes **in order**: `B.next Some(C)→None` (D_B), `A.prev Some(C)→Some(B)` (D_A), `C.prev Some(B)→None`
  (D_C). Real old Option Copy values are `Some(C),Some(C),Some(B)`. Afterward src's list is `[A,B]` with
  **correct live cached tail B**, original C is separately live but not a member, dst empty. Each
  source-issued parent/child, ProjectionId, old/current package, loan, Some occurrence Reset and original
  R/O/A/D responsibility is unchanged; nonCopy cleanup stays exactly 0/1/2/3/4/5 by allocation world. **No new
  core/issuer/owner law** is created, and cached-tail correctness is a library policy oracle, not a compiler
  membership theorem. See the exact source insertion and negative matrix in Draft17.36 §3.2b.6.
- **Gate C — DEFER / no-foreclosure:** arbitrary additional/reordered graph Changes, early C EndRoot/free,
  append of existing dst, stale cached-link traversal/match, five-H LiveTail/adoption, general
  owner/graph/ABI/module safe caller, public issuer, concurrency/transaction. The selected all-live sequence
  is not atomic; there is no reentrant observer in this closed source. A live-but-nonmember cached pointer is
  a **policy error**, whereas stale freed-root reloan/wrong D/retained occurrence ref is a **semantic safety
  error or fail-closed precision**. Wrong original, forged receipt, missed/duplicate A/D cleanup, or copied
  ptr as owner must reject.
- **Cost / C751 next-hop / STOP:** Existing same per-field Change certificate *may* extend from six to exactly
  nine with coherent before/after original-world/loan/Reset/old-result validation and C17 emission; merely
  deleting guards is unsafe. Size/OOM/negative/old-six regression and independent review costs are **not
  measured**; P1382's 1–3 P-day single-event guess is not a reliable nine-event forecast.
  [C751](https://github.com/wakairo/NewLang_Compiler/issues/1383#issuecomment-6840819296) requests a credible
  next hop: isolated original C could, **under separate future source selection**, end/free early with its own
  original A_C/D_C, then append already allocated dst using bounded B.next/dst.prev/A.prev Changes. A
  genuinely cached stale-C dereference negative would additionally need a separately selected link read/reloan
  path that rejects ended C. Neither future operation is admitted by this candidate and its cost remains
  UNKNOWN. If it requires another issuer, general graph/owner/callback mechanism, unsafe R/O/D/current/loan,
  or disproportionate trusted proof, **DEFER/STOP C** rather than expand fixture-only bounds.
- **VALUE-ALIGNMENT-RISK:** V1380 supplies a real historical cJSON freed-tail UAF motive, not NewLang
  correctness or measured incremental human UB-prevention audit/re-audit closure versus well-factored C and
  sound Rust safe facade. This all-live `[A,B]` state is a more meaningful precursor than an idempotent
  seventh, but no actual post-free append, ordinary-safe external API, ABI requirement or author/caller burden
  differential is proven. Product GO #624 PAUSED; H1 #268 HOLD.


### DI-021 — H5 post-exact9 original-C early EndRoot and live cached-tail read (Issue #1390, **ADOPTED / BOUNDED WHEN CURRENT_SPEC SELECTS Draft17.37**)

- **Authority/status:** **ADOPTED / BOUNDED only when the reviewed main `CURRENT_SPEC` selects Draft17.37 §3.2b.7**; prior anchored main `feb8398e136949b765fcfd3abf086f9ccbf145d8` selected Draft17.36 and did NOT admit postfree use.
  [Coordination C785 independent Gate E ACCEPT](https://github.com/wakairo/NewLang_Compiler/pull/1394#pullrequestreview-5887475888) is restricted to this exact source-only addition; historical
  [M #1390 frozen Gates A–C INITIAL](https://github.com/wakairo/NewLang_Compiler/issues/1390#issuecomment-6845196319)
  precedes candidate writing. Do not treat candidate blob, DRAFT PR or CI as source selection, or this index as
  a new public proof issuer.
- **Gate A/B — KEEP adopted bounds:** DI-009: five real independent R/O/Allocation/Storage/D and exactly 0–5
  failure-world discharge; DI-010: proper D-scoped original H ref and mode-preserving distinct field projection;
  DI-011–013: selected **two-H-only** known owner/LiveTail/custody, not available for H5 general owner transfer;
  DI-014: five original H, three fixed pointer fields, original six Changes; DI-020 **ADOPTED** exact nine
  all-live last-C unlink on Draft17.36 with correct current A.prev=Some(B), B.next=None, isolated but still-live
  C. Existing §10.1/§13.5a/§13.8/§17.4/§26.6–12/§27.3 core rules preserve liveness, hidden dependencies,
  exhaustive Copy Option match and affine availability. DI-001/006/007 historical loan/punctuation/generic
  projection concepts remain historical/Deferred.
  [M393 HOLD](https://github.com/wakairo/NewLang_Compiler/issues/393#issuecomment-6138373666) five-root fourth
  payload-u8 read is *not reopened*; DI-019's distinct two-H payload source confers no H5 privilege.
- **Gate C — INTENTIONALLY EXTEND SOURCE ONLY, selected only when CURRENT_SPEC→Draft17.37:** Reuse the complete exact9 fifth-success arm, after
  all nine legitimate Changes and all temporary loans closed. First early free **isolated original C** exactly
  once with its own original `ptr_C/D_C/Allocation_C` through
  `destroy→erase_slot/full raw→finalize_domain→deallocate` . Then with src/A/B/dst still alive read **the
  current A.prev** (fresh proper D_A read loan, authentic field/Some occurrence) into an ordinary Copy
  `Option<ptr<Node>>` ; exhaustively `match` its actual current value, and **only in Some**, ref_from_ptr(read,
  copied actual ptr, original valid D_B) must separately identify the genuinely live original B and
  `read(B_ref@next)` with current None. Both arms leave the four nonCopy survivors unchanged and join to the
  existing terminal release `dst,B,A,src` , with C absent from terminal cleanup because freed earlier. Same
  original five allocation sites; no new guest allocation, original 0/1/2/3/4 free on failure and 5 total frees
  on success. Old six and exact nine source remain untouched. A copied pointer is never A/D/Storage, nor list
  membership.
- **Negative/safety boundary:** saved prior `Some(ptr_C)` after actual C EndRoot cannot reborrow C under §10.1
  (liveness, same-D stability or actual freed Backing mismatch), even if pointer bits persist as a NewLang Copy
  locator. Wrong D_B/D_A, false Some payload/root, opaque field/ProjectionId or current-value fact alias, active
  C loan at EndRoot, lost/double original owner, stale conditional occurrence, forged source-bound read, missing
  failure refund or unsafe observer read of freed C must fail closed. An alive-but-nonmember C cached pointer is
  application **policy** error, not automatically UB. A future static negative's actual SOURCE/CHECK/owned/C17
  first refusal must be reported honestly, not labeled UAF proof when rejected as unselected source.
- **Gate C — DEFER/no-foreclosure and cost STOP:** No generic heap pointer graph, arbitrary borrowed match/owner
  transfer, fifth-root LiveTail, extra allocation, append, cached membership solver, external ordinary-safe
  API/module/ABI, callbacks/concurrency, H5 payload scalar, new public issuer/owner. The single closed
  read-after-free continuation may require the existing captured five-original closure to authenticate
  *read-only* field/current/Option-match B provenance beyond its currently write-bound certificate and strict
  C17 H-only allocation match. This is a **separate implementation precision/cost risk**, not semantic
  authorization: if independent trusted issuer/proof subsystems, unsafe scope/root/Domain derivation or
  disproportionate maintenance appear, **DEFER/STOP C**. Do not bypass read/match completeness or issue Known
  from host values. No source/native positive has been run under this proposal.
- **VALUE-ALIGNMENT-RISK:** True original-C lifetime end followed by fresh current cached-tail use is meaningful
  progress toward the historical upstream cJSON UAF, but still no delete→append, external ordinary-safe library
  facade or measured UB-prevention audit/re-audit dependency closure improvement for library author +
  ordinary-safe caller against well-factored C/natural sound Rust facade. Product GO #624 PAUSED, H1 #268 HOLD;
  new source evidence and private trusted costs need independent Coordination judgment.



### DI-023 — one contextual H read-root `unchecked ref_from_ptr(read,p,stable)` source surface (Issue #1407, **ADOPTED / BOUNDED when reviewed protected main CURRENT_SPEC selects Draft17.38**)

- **Authority/state:** **ADOPTED / BOUNDED SOURCE eligibility only on a reviewed protected-main branch whose CURRENT_SPEC explicitly selects Draft17.38; before such selection PROPOSED / UNMERGED**, historically anchored at protected Compiler/main `6e351e76ee8ef03cb77717375431462166e3b21a` / normative `CURRENT_SPEC`→**Draft17.37**. [M1405 C827 historical Gates A–C/FINAL](https://github.com/wakairo/NewLang_Compiler/issues/1405#issuecomment-6854203411) and [Coordination C831 candidate authorization](https://github.com/wakairo/NewLang_Compiler/issues/1405#issuecomment-6868259551) precede the [M1407 C832 frozen historical Gates A–C INITIAL](https://github.com/wakairo/NewLang_Compiler/issues/1407#issuecomment-6868458454) and this candidate. New **Draft17.38 §8.2/§10.1/§21.8** is **NOT canonical until a reviewed protected-main merge and explicit CURRENT_SPEC selection**; branch-local candidate selector and CI are not adoption. No checker/owned/C17/native PASS or general soundness implied.
- **Historical Gate A/B — KEEP normative meaning:** §8.2 author assumes only an **actually true but compiler-unproved** operation precondition; false assumption is NewLang UB Debug/Release. §10.1 true original ptr/current live root/BackingRegion/provenance/required read access and *actual same governing D* with **existing live** `stable:ref<read,LifetimeDomain>`; §11/§13 scope/loan/non-escaping and §17/§26 current/occurrence/Change+Reset; §20.2–4 explicit per-operation human proof and no hidden obligation on ordinary-safe caller. Preserve selected mode-prefixed H `ref_from_ptr(read,p,stable)` and bounded separate write mode, not arbitrary generalized pointer source.
- **Historical Gate B classification:** DI-001 operator separation; DI-006/007 bounded loan/ref projection; DI-009/010 original H issuance/Loan/D/Storage; DI-011–014/019–021 bounded owner/ref/source are **KEEP** in their own scope. DI-002 module privacy is **DEFERRED**, no hypothetical private barrier to excuse unsafe callers. Former nonnormative SurfaceDraft examples are historical, not a general unchecked syntax authority. [M1401 proposed Draft17.38 §3.2b.8 / DI-022 append](https://github.com/wakairo/NewLang_Compiler/issues/1401#issuecomment-6852306779) is **separate unmerged TEXT-ONLY** and deliberately **NOT selected or copied**; this distinct proposal uses **DI-023**, leaving DI-022 available for that unresolved historical question.
- **Gate C — INTENTIONALLY ADD only a contextual SOURCE form:** one exact H read-root operation `'unchecked' 'ref_from_ptr' '(' 'read' ',' ptr_name ',' stable_ref_name ')'` with real in-scope selected H ptr, genuine existing correct-D ordinary domain stability, bounded lexical scope and one source-span human premise annotation. §10.1's two-operand example is *conceptual*, not an additional selected H-call spelling. §21.8 does **not globally reserve** `unchecked`; `fn unchecked(...)` / `let unchecked = ...` / `unchecked(x)` retain ordinary name/call meaning where otherwise legal. Recognized malformed modifier is a source error, not fallback/overload. No generic unsafe call/block, no `unchecked ref_from_ptr(write,...)`, ambient function, new `requires fn` surface, user owner/issuer/graph/ABI, or automatic current-state/Some proof.
- **Safety/trust:** Author responsibility is only an actually true but checker-unproved §10.1 predicate at that exact operation. Compiler must preserve source-issued originals, real stable D/loan, typed ptr/mode, no authority amplification or fake owner/Allocation/Domain/Backing/Storage; do not publish human-assumed provenance as machine-proved `NL_CHECK_OK` without an honest assumption marker. Known-false stale/ended root/wrong-D or missing stable should fail closed. Accepted false human premise is UB and must never be executed as a negative native case. Preserve §20.4 ordinary-safe caller confinement across all safe-reachable legal writers, failure/cleanup and mutating paths.
- **STOP/value:** First source/grammar collision, false checked fact, missing original authority, nonescaping-scope failure, general proof issuer or caller hidden obligation ⇒ STOP C. P1403 confirmed source parser RED on an already-checked B read; P1406 did not demonstrate a **true-but-checker-unproved accepted** source. New source/checked owned/C17/native, human audit-locality gains vs well-factored C and sound Rust facade remain UNMEASURED. Product GO #624 PAUSED; H1 #268 HOLD.


### DI-024 — One cached-tail read while detached original C remains live (Issue #1840, PROPOSED / UNMERGED)

- **Authority and evidence.** [#1840 C release](https://github.com/wakairo/NewLang_Compiler/issues/1840#issuecomment-7186640260) authorizes candidate text only, anchored at `fae4ca7b05e2eb032e09b861acf2c9461b5e30d5`, CURRENT_SPEC → Draft17.38. [Historical Gates A–C](https://github.com/wakairo/NewLang_Compiler/issues/1840#issuecomment-7186610411) found the sequence unselected. [#1837 FIRST](https://github.com/wakairo/NewLang_Compiler/issues/1837#issuecomment-7186209863) fixed both sources; [#1837 FINAL](https://github.com/wakairo/NewLang_Compiler/issues/1837#issuecomment-7186481382) measured retained-live CHECK3 and a separate selected post-ending positive.
- **KEEP.** DI-009/010's original authority and scoped reloan, DI-014's five-original substrate, DI-020's all-live exact9 unlink, and DI-021's post-ending read with early original C release. DI-012/013 and [C843](https://github.com/wakairo/NewLang_Compiler/issues/1411#issuecomment-6869617184) keep two-H custody in its established scope. Retain M393's five-H payload HOLD and DI-023's distinct contextual `unchecked` selection.
- **INTENTIONALLY ADD one source-only alternative.** Proposed §3.2b.8 inserts one fresh actual `A.prev` Copy and one exhaustive match after the exact ninth Change, while detached C remains live with its original owner. Some reads actual `B.next` through the actual matched pointer and B's original live Domain. None completes locally without a read. Both arms preserve all five original obligations and continue into the existing `dst,C,B,A,src` cleanup. The five allocation-failure arms and the post-ending positive keep their existing behavior.
- **DEFER / no foreclosure.** Keep the earlier text-only append proposal DI-022 separate. No append/reattach, new allocation, general owner/issuer/membership, or public API/ABI/representation hiding comes from this addition. No core law is replaced. Independent Gate E, any canonical selection, and separately released implementation evidence remain pending. H1 HOLD / Product GO PAUSED.

### DI-025 — One shared writer for the two retained-live cache Changes (Issue #1860, PROPOSED / UNMERGED)

- **Authority and evidence.** Source-only candidate at `fca80629fd4fc47b824bc61fe561da5e751b8724`, CURRENT_SPEC → Draft17.39. [Gates A–C and frozen exact shape](https://github.com/wakairo/NewLang_Compiler/issues/1860#issuecomment-7193574409) · [Independent F conditional source conformance](https://github.com/wakairo/NewLang_Compiler/issues/1862#issuecomment-7193690645) · [Gate D text release](https://github.com/wakairo/NewLang_Compiler/issues/1860#issuecomment-7193715406). The closed five-root unit is the first source boundary. #1856 provides implementation evidence for the direct retained-live baseline. [#1856 adoption](https://github.com/wakairo/NewLang_Compiler/issues/1844#issuecomment-7193084945)
- **KEEP.** DI-009/010/014 original backing, custody and checked scoped projections, DI-020's exact9, DI-021's separate post-ending source, and DI-024's direct retained-live source. Keep DI-011–013 and DI-018 in their own composition profiles and DI-001/006/007's ordinary spelling and scope. §§13.5c, 17.4, 18 and 26 keep body-derived caller post-state, the actual old Copy, nonescape and occurrence semantics. The historical #894 proof adjudication and the byte-writer #1772 address different bounded paths. [Known-call proof history](https://github.com/wakairo/NewLang_Compiler/issues/894#issuecomment-6391931974) · [Byte-writer precedent](https://github.com/wakairo/NewLang_Compiler/pull/1772)
- **INTENTIONALLY REPLACE only the single-function source limit for one additive §3.2b.9 sibling, conditional on reviewed protected-main selection of Draft17.40.** The exact new ordinary helper sits between H and `main`. Its two named direct calls run under original A's separate existing write-ref loans at Changes 2 and 8, return the genuine displaced `None` and `Some(C)`, and leave the remaining exact9 Changes, actual retained-live read/match and all six cleanup worlds in their existing forms. `main` retains original ownership and recovers each complete raw Storage only after the corresponding typed original ends. The previously selected direct forms remain admitted.
- **DEFER / no foreclosure.** The candidate leaves general calls, projection operands, alternate loan and callable spellings, module/representation privacy, public API, reporting, owner transfer, membership and new issuers for separate decisions. After selection and separate release, require an authenticated caller-to-body-to-post-state relation for both calls before crediting native observations or author re-audit benefit. Stop at a materially new callable, trusted issuer or external interface. [Frozen value comparison](https://github.com/wakairo/NewLang_Compiler/issues/1836#issuecomment-7191892419)

### DI-027 — One same-scope typed read of a selected original Option-backed Array4 (Issue #2036)

- Status: PROPOSED (unmerged) until independently reviewed protected main adoption and explicit CURRENT_SPEC selection of Draft17.42. Candidate source: Draft17.42 §17.32.5; base Compiler/main ca1b592d327fcb139182a5dbf1115391b3367dcf / Draft17.40. This candidate is independent of the unmerged Draft17.41 / DI-026 / PR #1893; preserve its separate history.
- Gate A–C: [M #2036](https://github.com/wakairo/NewLang_Compiler/issues/2036#issuecomment-7299408665), [C Gate D release](https://github.com/wakairo/NewLang_Compiler/issues/2036#issuecomment-7299611649). KEEP DI-006 lexical loan, DI-007 original typed projection/dependency/mode, DI-008 whole consume and DI-016 selected direct Array4 construction, §§25–26 core. INTENTIONALLY EXTEND source eligibility only: one lexical read loan on a direct constructed original, actual typed literal index and same-scope read(array_element(r, usize(k))) for direct match or explicit discard. Ordinary lexical shadowing wins; no failed ordinary-call fallback; preserve scope/currentness and exact parent/index/child. No new issuer or owner law. Gate E hold / V2 clarification: syntactic nested-call candidate recognition is independent of operand type/literal/bounds; ordinary lexical binding resolution excludes the coupled core interpretation, and later typed eligibility/bounds checks retain the same literal-only positive source. Preserve the original V1 HOLD and review the exact V2 amendment separately; no scope expansion.
- Earlier options: [M #513](https://github.com/wakairo/NewLang_Compiler/issues/513#issuecomment-6208891023) held for construction plus projection; [#838](https://github.com/wakairo/NewLang_Compiler/pull/838) supplies finite constructor evidence, not read support. KEEP [#547 C adjudication](https://github.com/wakairo/NewLang_Compiler/issues/547#issuecomment-6229831374) for broader Copy/Option binding/return; DEFER span, dynamic index, general read/projection syntax, nonuniform initializers, owner/ABI/caller extension. The typed projection form follows the conceptual §25.2 and #513; no alternative source is permanently foreclosed.
- Evidence / STOP: All None results alone do not establish authentic access. Independently vary actual in-range index and original root, verify source-issued current child/read/loan relation and emitted actual original carrier operand/full Option stride; distinguish physical observation limits from value equality. Semantic bounds and provenance rejection are separate from unsupported source. New authority/issuer, unclear cost or unavailable authentic evidence -> HOLD C. SOURCE/CHECK/owned/C17/native for the new read NOT_RUN; no product-value or general-soundness claim.

### DI-028 — One present literal in a selected fixed Option-backed Array (Issue #2051)

- **PROPOSED (unmerged).** Draft17.43 §17.32.6, based on protected Compiler/main `05ccef5b7e3026b91bc748085237c84459d36d6b` and selected Draft17.42. Adoption requires independent review, protected main merge and explicit CURRENT_SPEC selection. [Gate A–C](https://github.com/wakairo/NewLang_Compiler/issues/2051#issuecomment-7310107408) · [C Gate D release](https://github.com/wakairo/NewLang_Compiler/issues/2051#issuecomment-7310128383)
- **KEEP** DI-001/006/007/008/016/027, the selected all-None controls, whole original and dependent current-child laws, and §§25–26. Earlier genuine Some in the selected H case (DI-014) supplies conditional-occurrence precedent in a different type and profile. **INTENTIONALLY EXTEND** only initializer eligibility for one immediate qualified Some with a typed u8 literal at any position per eligible constructor. Preserve the exact §17.32.5 read and its evidence boundary. The separate unmerged #273 and #1893 histories remain independent.
- **DEFER / no foreclosure.** Broader typed initializers, additional Some leaves, general Array/sum, standalone Option results and caller ingress, owner retention and destination effects require separate selection. KEEP the #547 composition adjudication. At Gate D, Gate 0 shows the earlier CHECK boundary only; authentic Some owned/C17/native and ordinary-caller behavior remain untested. HOLD at any required new issuer, wider source/authority, or unavailable authentic evidence. Product GO #624 PAUSED / H1 HOLD. [#547](https://github.com/wakairo/NewLang_Compiler/issues/547#issuecomment-6229831374) · [P2050 Gate 0](https://github.com/wakairo/NewLang_Compiler/issues/2050#issuecomment-7309929636)

### DI-029 — One local Some-arm destination update (Issue #2056)

- **PROPOSED (unmerged).** Draft17.44 §17.32.7 from protected Compiler/main `33378fdc0d3196cf3c59334b4352aa6ddf7f4200`, CURRENT_SPEC → Draft17.43. Adoption requires independent review, protected-main merge and explicit CURRENT_SPEC selection. [M candidate](https://github.com/wakairo/NewLang_Compiler/issues/2056#issuecomment-7330411019) · [F textual disposition](https://github.com/wakairo/NewLang_Compiler/issues/2057#issuecomment-7330498324) · [C clarification](https://github.com/wakairo/NewLang_Compiler/issues/2056#issuecomment-7330512563) · [Gate D release](https://github.com/wakairo/NewLang_Compiler/issues/2056#issuecomment-7330523665)
- **KEEP** DI-016's whole Array original and four fixed children, DI-017's exact named two-`u8` nominal and direct-field authority, DI-027's one typed same-loan read and ordinary lookup, DI-028's Some literal and all-None controls, and #547's requirement for explicit eligibility before wider Copy/Option composition. **INTENTIONALLY EXTEND** source eligibility only for the single local composition in proposed §17.32.7. Reuse the existing package, scoped-loan, Change and join rules. [C #547](https://github.com/wakairo/NewLang_Compiler/issues/547#issuecomment-6229831374) · [Bounded combination precedent](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354167119)
- **DEFER / no foreclosure.** Wider mixed contexts, additional loans/writes, caller ingress and owner proof, external/tagged results and destination effects, module/ABI and new authority require separate decisions. Hold on an unresolved ordinary closure, authority, source-evidence or scenario boundary. The witness and refusal are predictions. Product GO #624 PAUSED / H1 HOLD.

### DI-030 — Type-driven nominal-family application and whole-value Copy (Issue #2117)

- **PROPOSED (unmerged).** Candidate Draft17.45 §21.4a, directly from protected Compiler/main `42bfd179ff4bbb73407d3bfe4a812c15d0f8abe7` / Draft17.44; only reviewed protected-main merge and explicit CURRENT_SPEC selection can adopt it. [M Gates A–C](https://github.com/wakairo/NewLang_Compiler/issues/2117#issuecomment-7407884562) · [C type-driven direction](https://github.com/wakairo/NewLang_Compiler/issues/2117#issuecomment-7408088153) · [C Gate D release](https://github.com/wakairo/NewLang_Compiler/issues/2117#issuecomment-7408747634) · [C source review notes](https://github.com/wakairo/NewLang_Compiler/issues/2117#issuecomment-7408775954).
- **KEEP** §§4.6–8, 16.1–2, 21.1–4, 23 and 28: one family/formal declaration, resolved-argument nominal identity, actual substitution, concrete properties and target layout; unconstrained Sized is not Copy/Discardable; whole Copy/consume and ordinary field/lookup rules. DI-001–005's punctuation, lexical/associated distinction, future module/private/primary/Self and receiver alternatives, DI-006–008/016/017's bounded loans/projections, whole consumption, Array and non-generic record decisions carry forward. [Legacy audit #153](https://github.com/wakairo/NewLang_Compiler/issues/153) · [C inventory #700](https://github.com/wakairo/NewLang_Compiler/issues/700#issuecomment-6312988653) · [S #2086](https://github.com/wakairo/NewLang_Compiler/issues/2086#issuecomment-7367496804).
- **INTENTIONALLY EXTEND source only:** the bounded one-parameter family, explicit construction and exact whole-pattern type application, actual typed local Copy. First argument choices u8/byte and the two-field source envelope are not the general instantiation algorithm. Use the adopted named u8-to-byte conversion [#1888](https://github.com/wakairo/NewLang_Compiler/pull/1888) before construction as an explicitly selected input-side composition, not post-pattern conversion; keep one whole pattern per main lexical scope, with one/two original constructions and separate same-unit per-instance observations. Same-layout different arguments must reject an exact-type mismatch; ordinary freshness is not waived. [P measured prep #2118](https://github.com/wakairo/NewLang_Compiler/issues/2118#issuecomment-7408214483): declaration/type-application first syntax refusals, plain whole-pattern/native control, post-pattern conversion CHECK fence. No measured combined producer/pattern generic source is claimed.
- **DEFER / no foreclosure:** additional resolved Sized arguments (e.g. different-layout usize), non-Copy whole consume end-to-end, generalized fields/projections/loans, post-pattern conversion and extra block/call composition, dependent associated registration and generic functions, module/ABI/visibility and new authority. A later argument uses the same substitution/identity/property/layout model; extra source/lowering and responsibility tests are separate. Stop at an independent producer/consumer cost or new authority boundary rather than special-case the examples. Legacy original M0 materials unavailable on inspected main; prior audit and Ledger used, not exhaustive historical search. SOURCE/CHECK/owned/C17/native of candidate NOT_RUN. Product GO #624 PAUSED / H1 HOLD.


### DI-031 — One different-layout Sized argument in the nominal-family slice (Issue #2124)

- **PROPOSED (unmerged).** Draft17.46 §21.4b from protected Compiler/main `25773b4dc2b6394f8c5dba97fe1b8eb1da77e750` / Draft17.45. Adoption requires independent Gate E and reviewed protected-main selection. [C Gate D release and historical comparison](https://github.com/wakairo/NewLang_Compiler/issues/2124) · [DI-030 Gate D](https://github.com/wakairo/NewLang_Compiler/issues/2117#issuecomment-7408747634) · [Gate E adoption](https://github.com/wakairo/NewLang_Compiler/issues/2117#issuecomment-7410354562) · [adopted implementation and CI](https://github.com/wakairo/NewLang_Compiler/pull/2122#issuecomment-7418140419).
- **KEEP** DI-030's declaration/argument identity, actual substitution, derived properties, definition-time checking, lexical/type/whole-pattern rules, and the selected u8/byte paths and named octet producer. KEEP DI-001–005, DI-009, DI-016/017 and §§4.6–8, 6, 16, 21, 23, 28. **INTENTIONALLY EXTEND** source eligibility only for the additional resolved usize argument and direct explicit representable usize(n) in its dependent field; same one/two-original total and one whole-pattern/typed local Copy scope, including mixed and same-argument originals. Preserve the ordinary literal/type/field error layers; no example-name or numeric-value special case.
- **Target layout and alternatives.** [P2123 measured preparation](https://github.com/wakairo/NewLang_Compiler/issues/2123#issuecomment-7428060442) stops the new argument at CHECK, reports usize layout unknown and a separate target-fact layout probe, not ordinary source-owned or native success. Existing scalar or named-call routes suffice when a record is unnecessary; plain mixed-width record and additional producer/consumer compositions hit separate gates. Require actual target-associated size/alignment/range for the existing C17 size_t carrier, type-driven aggregate layout and generated C17 assumption checks; do not turn measured host sizes/offsets into language law or infer alignment from range. Preserve old evidence, both field-order/mixed/same-argument controls and actual wide values/typed Copy. [§23](reference/NewLang_v0_spec_Draft17_46.md#23-aggregate-layout) remains opaque.
- **DEFER / no foreclosure.** Additional producer/consumer shapes, more source features, generic functions, dependent associated registration, non-Copy, new layout query/API/ABI and new owner/issuer remain separate. HOLD for C if reliable target binding, compatibility or evidence requires a new authority/ABI. Actual SOURCE/CHECK/owned/C17/native for the new slice NOT_RUN; Product GO #624 PAUSED / H1 HOLD.

### DI-032 — Ordinary by-value Copy nominal products (Issue #2154)

- **PROPOSED (unmerged).** Draft17.47 §16.4 on protected Compiler/main `ceeb866f69a7cdd237edf4a7fc4124067d0bfe6b` / Draft17.46. Requires independent Gate E and protected-main CURRENT_SPEC selection. [M historical preflight](https://github.com/wakairo/NewLang_Compiler/issues/2154#issuecomment-7477894478) · [C Gate D release](https://github.com/wakairo/NewLang_Compiler/issues/2154#issuecomment-7477968586) · [Candidate §16.4](reference/NewLang_v0_spec_Draft17_47.md#164-draft1747--ordinary-by-value-copy-nominal-products).
- **KEEP** DI-017's field/declaration and actual child identity, DI-018's exact H+T coexistence and original authority, and DI-030/031's existing family declaration/arguments, exact substitution, derived properties and previous valid routes. Preserve ordinary source order, actual packages, fresh placements, scope/currentness, and §23 opaque target layout. [Two-u8 source history](https://github.com/wakairo/NewLang_Compiler/issues/673) · [H+T Gate E](https://github.com/wakairo/NewLang_Compiler/issues/749#issuecomment-6354167119) · [Draft17.46 adoption](https://github.com/wakairo/NewLang_Compiler/issues/2124#issuecomment-7431302235).
- **INTENTIONALLY REPLACE** the ordinary-only leading/single/two-`u8` admission and the existing family's closed use-context fences only in the new ordinary product category. A finite completed Sized/Copy product is eligible compositionally, including eligible nested and existing concrete applied products. The exact whole value, direct lexical field and ordinary by-value call/result rules apply to the specified positions. Keeping the older finite profiles alone or adding a new mixed-width sample would leave the underlying ordinary source restriction. The previously selected exact plain formal remains an implementation/control precedent. [C exact plain formal ruling](https://github.com/wakairo/NewLang_Compiler/issues/2150#issuecomment-7474248214).
- **DEFER** new family schemas or arguments, generic functions, recursive H/Array/sum/authority-bearing member composition, new ref or ptr projections, new issuers, broader ABI, visibility and separate compilation. The earlier source and evidence remain recoverable. Compiler SOURCE/CHECK/owned/C17/native under this candidate are **NOT_RUN**. Product GO #624 PAUSED / H1 and #2116 HOLD.

### DI-033 — Bounded ordinary non-Copy whole-value transport in the two-H unit (Issue #2190)

- **PROPOSED (unmerged).** Draft17.48 §18.1d from protected Compiler/main `0aad269f9d3d2b11970d66c3c366be6634da7f30` / Draft17.47. Independent Gate E and reviewed protected-main CURRENT_SPEC selection required; C separately freezes Trial 11. [C RELEASE](https://github.com/wakairo/NewLang_Compiler/issues/2190#issuecomment-7614277208) · [S Gate 0](https://github.com/wakairo/NewLang_Compiler/issues/2188#issuecomment-7614247794).
- **KEEP** DI-009/010's exact H allocation, failure, scope and original authority; DI-011's independent definition and every actual caller proof; DI-012's actual detached live-tail relation and DI-013's precise custody/known-None/pre-consume refusal rules; DI-008 and §§4.7/14.5/16.1/18.2–8/26–27 value/placement distinction. [Prior source decisions](https://github.com/wakairo/NewLang_Compiler/pull/195#issuecomment-6058758846) · [LiveTail](https://github.com/wakairo/NewLang_Compiler/pull/207#issuecomment-6062271098) · [custody](https://github.com/wakairo/NewLang_Compiler/pull/215#issuecomment-6071900405). Historical surface experiments are not current authority. KEEP DI-032's structurally Copy rule; no general authority-bearing product.
- **INTENTIONALLY EXTEND / clarify source only**: T08 one/two local packet rebinds after loan close; T09a same producer's complete constructor or local tail/Return; T09b one transparent LiveTail direct relay (one/two calls); T11 same relay contract for already existing OneBacking before whole destructure at one actual allocation success site; T12 exact same-packet normal unit terminal fork, not general non-Copy join. The source-bound choices are finite; no carrier/name/shape-specific transport semantics or new authority. Existing selected zero-hop/retained/custody and 0/1/2 cleanup stay unchanged. The fixed retained and fork runners report prior CHECK/owned success and C17 refusal, not native evidence; those refusals are not semantic oracles.
- **DEFER / no foreclosure.** Other non-Copy declarations/signatures, arbitrary relay chains/cross-composition, generic/associated/indirect/recursive calls, additional allocation/lifecycle, distinct owner joins and post-consume refund, new ABI/authority/issuer. STOP at incompatible source or proof. Prior Ledger/history and unavailable complete legacy Surface/M9 original materials are preserved as such, not claimed exhaustively read. New source/implementation/F/R/native NOT_RUN, Product GO #624 PAUSED / H1 and #2116 HOLD.

### DI-034 — Whole original OneBacking IF/Return selection (Issue #2198)

- **PROPOSED (unmerged).** Draft17.49 §18.1e from protected Compiler/main `b0713e4c8b6221be5ecccfed9f8f73c5bb3908a7` / Draft17.48. Independent C Gate E, a source freeze before production release and protected-main CURRENT_SPEC adoption apply. [M #2198](https://github.com/wakairo/NewLang_Compiler/issues/2198) · [F premise questions](https://github.com/wakairo/NewLang_Compiler/issues/2196#issuecomment-7637694449).
- **KEEP** DI-008–013/032–033 and §§3.2, 13.5a–c, 18.5–8, 19.1, 26–27. The older topology, custody, grants, source alternatives and Copy product boundaries remain authoritative in their selected profiles.
- **INTENTIONALLY EXTEND source only.** Choose between actual original full pre-slot grants of the existing nested two-site allocator by ordinary IF and Return, with matching explicit peer/failure raw discharge and exact result use. Each edge conserves authority and its correlated lifecycle and caller state. Add a same-original LiveTail IF control using the established terminal route. No additional core rule or issuer. [Trial 11 decision](https://github.com/wakairo/NewLang_Compiler/issues/2190#issuecomment-7614576076).
- **DEFER** §§18.1b–d rewrite, distinct LiveTail alternatives and broader owner/control/call surface. Preserve prior evidence. Compiler SOURCE/CHECK/owned/C17/native for the candidate **NOT_RUN**. Product GO #624 PAUSED / H1 and #2116 HOLD.

### DI-035 — v0 第一束：exact-layout、raw bytes、動的 claim、アドレス観測（Issue #2238）

- **PROPOSED (unmerged)（提案時の状態）。** #2240 を採用した protected main `fcba47ca84b49720d35caf2633a75eac6cad664d`／`spec-v0-draft17.49` からの第一束。[#2241](https://github.com/wakairo/NewLang_Compiler/pull/2241) の採用時に固定パスの条文が効力を持つ。[C 作業認可](https://github.com/wakairo/NewLang_Compiler/issues/2238#issuecomment-7686356608) · [日本語の条文案と正負例](https://github.com/wakairo/NewLang_Compiler/issues/2238#issuecomment-7686281302)。
- **従来の裁定。** Draft 5 は BackingRegion／Allocation と別の occupancy、Storage split/merge と slot roundtrip を Provisional とした。Draft 14–17 は raw copy と typed move／opaque relocation を分離し、後者に同一 place の no-op、別 place の fresh provenance、同じ governing Domain、重なり差分の責務保存を求めた。Draft 17.2 は §9.3 の公開座標と §24.1a の authority-free `storage_addr`、Draft 17.3 は metadata 再構成から origin-bound transfer への制限を選んだ。DI-008 の旧 workload の観測と DI-009 の exact-layout／明示的失敗を区別する。旧 Surface/M9 原資料の全文は未照合。 [旧Draft17.49 §34](https://github.com/wakairo/NewLang_Compiler/blob/68e541f70ba39a0ef09000a675d9b9f2f0b444ee/docs/reference/NewLang_v0_spec_Draft17_49.md#L14108) · [観測の旧比較 #153](https://github.com/wakairo/NewLang_Compiler/issues/153)。
- **KEEP。** exact-layout の全 backing／slot／typed root の開始・終了・解放、Allocation と Domain の独立した責務、元 origin と各失敗経路の保存、現 claim に対する raw byte read/write/copy、固定 Array 由来の scoped span、§10 の opaque な pointer アドレス観測。Whole raw claim 内の byte 操作は claim-relative bounds と target access に従う。raw bytes や同じアドレスから権限・生存を導かない。
- **INTENTIONALLY REPLACE / DEFER。** 旧 §3.6/15 の動的責務規則は §15 に統合し、付随する公開 claim 抽出・返却／recovery と custom span、split/merge・opaque relocation・公開 `storage_addr`／`uintptr` を Deferred とする。固定 Array と独立 backing の一般則で必要な typed 操作を表せる。型付き ptr ができる前の raw backing アドレス比較は戻せるが現時点の必須能力ではない。same-address `realloc` の旧調査は epoch と per-root 相関を持つ privileged adapter を条件とした未採用の結果。[#29](https://github.com/wakairo/NewLang_Compiler/issues/29) · [#263](https://github.com/wakairo/NewLang_Compiler/issues/263#issuecomment-6091078542) · [#374](https://github.com/wakairo/NewLang_Compiler/issues/374)。
**Deferred と Policy に残る選択**（保持する機構の実際の表層は別途確定する）。

| Deferred の機構 | 利用者が選べる範囲への影響 |
| --- | --- |
| raw Storage split／merge | 独立した exact grant の取り方と、一つの raw claim 内の配置・offset・更新順を選べる。同一 backing を複数の公開 claim に分けて再結合する方法は範囲外。 |
| opaque relocation | 安定した配置、論理 handle、detach/relink、前提を満たす別の slot への typed 移送を選べる。元と移動先の範囲が重なる原子的移設は範囲外。位置を指す既存 ptr は typed 移送でも付け替わらない。 |
| 動的な owner／receipt、claim の抽出・返却と whole Storage の回収 | metadata、公開更新順、失敗時の返却・復元、独立した backing 間の責務の分け方を選べる。同一 backing の可変 live/vacant 部分を公開の独立 claim として再貸出・回収する方法は範囲外。 |
| custom backing 由来の scoped span | 固定 Array の部分範囲・mode・利用順を選べる。任意の backing や live prefix を contiguous な公開 span にする入口は範囲外。 |
| `storage_addr` | 明示した owner／handle による backing の識別と、既存の typed ptr 由来の opaque address 比較を使える。typed lifetime 前の raw backing の住所比較は範囲外。 |
| 公開 `uintptr` と座標保証 | target layout と claim-relative offset で配置計算を選べる。数値住所の変換、congruence や順序を ordinary source で使う計画は範囲外。 |
| 外部 backing の公開 adoption（従来の Deferred） | allocator や保管先の方針に新たな固定を加えない。任意の外部 allocator・shared mapping・device backing を ordinary safe issuer に接続する表層は範囲外。 |

allocator の具体的な選択を ordinary source で表せる範囲は表層の裁定事項。Domain 粒度、正当な解放順、失敗時の処理と移転先は利用者の方針とする。[§34.1](reference/NewLang_v0_spec.md#341-第一束の-v0-解析能力) · [拡張順と観測設計](NewLang_v0_Completion_Design.md)

- **残す検証と no-foreclosure。** 各 allocation 失敗の original 責務、exact size/alignment、異 origin、active loan／stale ptr、raw の Defined／Unspecified・重なり・bounds、fixed span の scope／mode、metadata からの claim 偽造を確認する。後の partition／region API は一意の origin・outstanding claim・失敗時の責務を保つ。一般 allocator/loan/sum surface、stale ptr からの新しい観測、H の個別 source fence の裁定は別工程。Gate E と採用は C。source/CHECK/native の実行検証は未実施。

### DI-036 — 既存の non-Copy 全体移転と IF／Return（Issue #2243）

- **PROPOSED (unmerged)**。protected main `61e6e706fdf2401929615cf1b2927cdeb2305524`／`spec-v0-draft17.50` から §§18.1d–e を整理する。[C の固定条件](https://github.com/wakairo/NewLang_Compiler/issues/2243) · [従来の条文と正負例](https://github.com/wakairo/NewLang_Compiler/blob/spec-v0-draft17.50/docs/reference/NewLang_v0_spec.md#L7481-L7596)
- **KEEP**。DI-008 の whole consume、DI-009/010 の元の exact grant と失敗、DI-011 の独立定義検査と実 call、DI-012/013 の元の live root・custody・pre-consume refusal、DI-032 の ordinary Copy product の境界。DI-033 の producer の tail/Return と同一 packet の unit MATCH、DI-034 の同じ live root と異なる pre-slot grants の IF に課された元の権限と出口の責務を保持する。[旧 source 裁定 #2190](https://github.com/wakairo/NewLang_Compiler/issues/2190#issuecomment-7614576076) · [旧 source 裁定 #2198](https://github.com/wakairo/NewLang_Compiler/issues/2198)
- **INTENTIONALLY REPLACE**。既存 package の移転には実 whole value-use、独立に検査した direct relay、各出口の責務と元の相関を用いる。LiveTail や OneBacking の名前、連続した一回・二回の転送、又は二種類の転送の選択を合格条件に置く案は、同じ責務が保たれる経路にも個別の source 裁定を必要とした。旧 carrier の構成・発行と実測の来歴は既存の固定記録を参照する。ABI、physical copy、証明のデータ構造はこの裁定で指定しない。
- **DEFER**。任意の異なる live typed root を合流後も追う分析。ただし、完結した二つの live package の一つを lexical IF の腕の tail で選び、残りをその腕で終える形は、オーナーの決定（2026-12-27、[#2560](https://github.com/wakairo/NewLang_Compiler/issues/2560)）で §18.1e に採用した。利用者は既存の live root の維持、所有権を明示的に返す先、元の backing や Domain の粒度、配置と終端順を選べる。結果がどの異なる live typed root を保持するかを通常の IF だけで推論する範囲は保留する。この保留と、次の項の MATCH／loop result は、DI-067 で範囲を改めた。
- **DEFER**。general MATCH／loop result、間接・再帰 relay、新しい構成・issuer、consume 後の refund。利用者が選ぶ allocation と失敗・解放方針は、成立済みの allocation と direct-call／正常出口の経路で明示する。再帰・動的呼出し・loop をまたぐ相関と、consume 後に責務を戻す新しい protocol は範囲外。
- 旧 §§18.1b–c の carrier 発行・custody の source は現行規範を参照する。旧 Surface/M9 原資料全体と、候補の compiler conformance は未照合。Product GO #624 PAUSED／H1 HOLD。

### DI-037 — exact-layout root の ordinary source（Issue #2245）

- **PROPOSED (unmerged)**。protected main `61e6e706fdf2401929615cf1b2927cdeb2305524`／`spec-v0-draft17.50` と、第二束 #2244 の固定候補 `baf70068b2266f9a1f6ff0420bf171624819dbfc` を照合した。[着手前の固定条件](https://github.com/wakairo/NewLang_Compiler/issues/2245) · [先行候補](https://github.com/wakairo/NewLang_Compiler/pull/2244)
- **KEEP**。DI-006/007 の既存 function-shaped lexical loan、同じ実 place／scope、write と exclusive の区別、checked ptr への stability。DI-009/010 の元の matching exact grant、Option、明示 Domain の開始終了、既存の H source の成立条件。#153 の試作 `loan … as …` 四 mode と、旧 layout 値を引数とする success-only の `heap_allocate(size,align)`／`into_storage` と比較した。現行の形なら既存の body／lookup と genuine None／Some を使い、実装に公開 size/align 値や新しい lifetime 構文を要求しない。[旧 loan 監査](https://github.com/wakairo/NewLang_Compiler/issues/153) · [旧 allocation 裁定](https://github.com/wakairo/NewLang_Compiler/issues/169)
- **INTENTIONALLY REPLACE**。§3.2a の経路で、H の名前・構造、確保位置の数や固定順の条件を、既に適格な nonempty Sized／Discardable 型と、実 grant・slot・root・Domain・正常出口の条件に置き換える。ABI、target-private layout、proof の表現は指定しない。各成功の元の責務は source の explicit Option で利用者が受け取り、実際の関係が証明できる限り配置・Domain 粒度・更新や解放の順を選べる。
- **DEFER**。source で allocator を差し替える一般 interface、公開 size/alignment または外部 backing の adoption。利用者は同じ typed grant の配置・受取り順・Domain を決められる。allocator の差し替えや任意の外部領域を取得する表層は保留する。
- **DEFER**。general sum declaration、新しい ptr/ref projection、任意の exclusive-write／span acquisition、非 Discardable な stored value の新しい受取り。書き手は既に選択された Option/Result、typed loan、既存 take をそれぞれの規則で使える。新しい variant を利用者が宣言する表層と、新しい package を伴う終了経路は後続裁定。旧 Surface 原本全体と実 compiler conformance は未確認。安全性観測と Product 採否は実装・検証工程に残す。

### DI-038 — 利用者定義の concrete closed sum と payload occurrence（Issue #2247）

- **PROPOSED (unmerged)**。採用済み `61e6e706fdf2401929615cf1b2927cdeb2305524` の §26 と第三束 #2246 固定候補 `5a33828171d43c926ce10f50047fc607cc810d79` の貸出・名前解決を照合した。[着手前の固定条件](https://github.com/wakairo/NewLang_Compiler/issues/2247) · [第三束](https://github.com/wakairo/NewLang_Compiler/pull/2246)
- **KEEP**。DI-001/#150 の `Type::Variant`、§26 の nominal／closed、通常の Copy／whole consume、明示 ref の mode と actual occurrence の依存、親 root と payload の区別、旧 `Option`／`Result` の選択済み source。DI-002 の future visibility と DI-013 の二つの厳密な known-None 例外を、それぞれの成立範囲で保持する。§16.4 の積が許す member 型の範囲と、専用 carrier の元権限を作る境界を保存する。
- **INTENTIONALLY REPLACE**。旧 §26.1 の概念 `sum Option<T>`／`sum Result<T,E>` を一般宣言として黙示する案と known sum に限る選択の間で、まず concrete non-generic `sum Name { Empty, Data(Type), }` を選ぶ。既存の型・値・分岐規則を利用し、同じ payload 型でも解決済みの名義型と variant を識別する。旧 dotted constructor は receiver／field の区別を阻むため再選択しない。 [#150](https://github.com/wakairo/NewLang_Compiler/issues/150) · [旧 source の採用 #151](https://github.com/wakairo/NewLang_Compiler/pull/151)
- **DEFER**。利用者定義の generic sum は保留し、利用者は具体 payload ごとの型と variant を宣言できる。直接の多 payload と積 member への新しい sum の組合せは保留し、既に選ばれた積を payload に使う配置は可能。広い pattern と implicit borrow は保留し、利用者は明示した loan と exhaustiveness を使って失敗時の処理や権限の行き先を選べる。module／variant visibility と ABI は保留し、同じ unit の内部で opaque な表現の sum を構成できる。
- 旧 Draft と DI、#150、#151、#214 を照合した。旧 M9 の原資料全文、候補の compiler conformance と製品価値は未確認。Product GO #624 PAUSED／H1 HOLD。

### DI-039 — H の固定フィールド・実 root・所有権移転の一般則（Issue #2249）

- **PROPOSED (unmerged)**。規範 `spec-v0-draft17.50` と第四束 #2248 の固定候補 `d2b8cdc4e2e17a5921b9e475870287bdcda0e2aa` に基づく。[着手前の条件](https://github.com/wakairo/NewLang_Compiler/issues/2249) · [従来の採用済み本文と旧 witness](https://github.com/wakairo/NewLang_Compiler/blob/spec-v0-draft17.50/docs/reference/NewLang_v0_spec.md)
- **KEEP**。DI-007/009–010/017–019 の mode と fixed ProjectionId、実 O/R/D/A、exact grant と failure、read/write と現在値、型の transactional completion。DI-011–013 の独立定義と actual call、legacy LiveTail の core issuer と custody での旧 None 証明。旧 H+T が成立する組合せを残す。 [H+T 実採用 #751](https://github.com/wakairo/NewLang_Compiler/pull/751) · [旧 LiveTail #207](https://github.com/wakairo/NewLang_Compiler/pull/207) · [旧 custody #215](https://github.com/wakairo/NewLang_Compiler/pull/215)
- **INTENTIONALLY REPLACE**。DI-014、DI-020、DI-021、DI-024、DI-025 の型名・field 数・確保数・Change 順による正例個別の入口を、actual scoped field、実現在値、適格な explicit EndRoot と matching cleanup に置き換える。DI-024 と DI-025 の PROPOSED は古い来歴で、実際に採用された。過去の H scalar payload に対する狭い保留は、当時の別個の profile 範囲と証拠として保持する。今回の source 適格性は実 Copy field の証明による。採用済み原本、最後の C の早期終了と retained-live の両方、共有 writer の比較を固定版に残す。 [DI-024 採用記録](https://github.com/wakairo/NewLang_Compiler/issues/1840#issuecomment-7189849981) · [DI-025 採用記録](https://github.com/wakairo/NewLang_Compiler/issues/1860#issuecomment-7196342761)
- **選ぶ通常経路**。有限な自己 pointer 型と separately issued authority を使う monomorphic product、actual scope を保つ直接呼出し、明示の displaced value と exhaustive match。型の並びやリンクによって owner trait／new issuer を得ない。C の処理時点、field の名前・本数、配置及び合法な cleanup の順は利用者が選べる。
- **DEFER**。任意の graph membership や owner 推論、相互 pointer recursion、一般の循環的な合流、並行／再入による publication、公開 issuer と新しい unchecked。利用者は有効なポインタのつなぎ直しと明示した責務を選べる。現在の証明を越える関係を言語が自動発行する仕組みは保留する。DI-023 の author-qualified H read は従来の正確な適用位置に限る。 [旧 unchecked 裁定 #1407](https://github.com/wakairo/NewLang_Compiler/issues/1407)
- 旧 Surface/M9 の原資料全文、現行 compiler での新しい一般則の conformance、製品価値は未確認。

### DI-040 — whole raw・固定 Array/span・全体消費の公開 source（Issue #2251）

- **PROPOSED**。正本 `spec-v0-draft17.50` と第6ステップ #2250 の固定候補 `7d5ca2525336a2b850f64c67e619073e851e7f89` に基づく。 [事前に固定した能力と範囲](https://github.com/wakairo/NewLang_Compiler/issues/2251)
- **KEEP**。DI-008 の全体消費、DI-009/035/037 の実 grant と元の backing・raw authority、§24 の read/write access・範囲・Defined／Unspecified、§25 の fixed child と scope。固定 Array の既採用経路 #533／#2042／#2053／#2060 は §25.2b で規範へ再接続する。固定パス移行で本文の §17.32.5 の参照が切れていた。元の適用範囲、ordinary lookup、実 original／child／arm／Change の証拠を保持する。 [凍結した旧規則](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec_history.md#L175-L451) · [raw scalar の旧採用 #7](https://github.com/wakairo/NewLang_Compiler/pull/7)
- **SOURCE を選ぶ**。既存の lexical loan と位置引数を用い、whole raw の現在の claim、実 fixed Array の span と element／subspan、既に得た Array 値と inline nonescaping consumer をつなぐ。§3.2a の実 raw grant を使う。named arguments、専用 loan、暗黙の Array decay、一般 callable API は採らない。`consume_array` は各 index の実値を一度受け渡し、各 invocation と正常出口で責務を処理する。元の非 Copy 要素についての動機は live な Option の envelope を暗黙に捨てずに閉じることだった。 [保存された全体消費の動機 #537](https://github.com/wakairo/NewLang_Compiler/issues/537)
- **DEFER と投資範囲**。§34.6 で public raw observer・追加の authority 経路・FFI・追加 lifecycle を既選択 source と区別する。#2110 で保留した raw helper の formal／call とコンパイラ実装・探索をこの候補では再開しない。旧比較どおり、実 raw backing の保持が不要なら typed 値や固定 Array が候補に残る。 [旧 C 裁定 #2110](https://github.com/wakairo/NewLang_Compiler/issues/2110#issuecomment-7404061454) · [製品評価の正本](NewLang_Product_Value_Strategy.md#11-ub-prevention-audit-locality-value-hypothesis)

### DI-041 — v0 規範の日本語化・数値の解析下限・凍結候補（Issue #2253）

- **PROPOSED**。第7ステップ固定候補 `70b66f4c0155a8606d9e101597244a3dbbb38378` が比較元。§§3.2、16.4、21.4a–b の旧例と経緯は固定参照で保ち、既存の狭い source 条件を適用する。旧 CURRENT_SPEC が Draft file を選ぶことを要求していた文面は、採用済みの意味と現在の固定パスに合わせる。 [scope #2253](https://github.com/wakairo/NewLang_Compiler/issues/2253) · [C832 採用](https://github.com/wakairo/NewLang_Compiler/issues/1407#issuecomment-6870140584) · [17.45 採用](https://github.com/wakairo/NewLang_Compiler/issues/2117#issuecomment-7410354562) · [17.46 採用](https://github.com/wakairo/NewLang_Compiler/issues/2124#issuecomment-7431302235)
- **KEEP**。通常算術の数学値と値域、非ゼロ、signed の商と余りの差、§6 の literal、値保持変換と `byte`／`u8` の全単射。完成規則の解析下限を actual value、比較から得た範囲と非ゼロ、同じ値の Copy、到達辺と失効で決める。旧 #2236 の限定成功と #2235 の二つの未達を保つ。§5.5 の既存 unsigned shift では左の型と `n < N` を維持する。 [旧数値規則](https://github.com/wakairo/NewLang_Compiler/blob/70b66f4c0155a8606d9e101597244a3dbbb38378/docs/reference/NewLang_v0_spec.md#L1487-L1650) · [独立の旧実測](https://github.com/wakairo/NewLang_Compiler/issues/2235#issuecomment-7685603500) · [四層のユーザー裁定](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-7688098818)
- **SOURCE を選ぶ**。旧 §5.5 は shift の右引数型を固定していなかった。§5.1 が回数を表す `usize` を、ここで右引数の型として選ぶ。同じ `uN` を両側に要求して左の幅に回数を結び付ける案や、複数型を暗黙変換する案は採用しない。回数を保持・比較する既存の quantity 操作と同じ型で、上限は実際の左 operand の幅から決める。 [旧 §5.5](https://github.com/wakairo/NewLang_Compiler/blob/70b66f4c0155a8606d9e101597244a3dbbb38378/docs/reference/NewLang_v0_spec.md#L1572-L1583)
- **DEFER**。`char` の公開表現と同幅整数の再解釈の公開 source、数値専用 `unchecked`、一般の `requires fn`／dependent registration は今ある公開範囲に追加しない。利用者は既選択の数値型と値保持変換による算術・guard、`byte` の明示 codec を選べる。文字表現の policy や整数の公開 memory layout をここで固定しない。
- **完成の観測**。仕様候補のテキスト検査と独立審査、保護 main／版 tag での採用、凍結後の独立 source/oracle、compiler 実測、製品価値の判断は、それぞれの実施条件と証拠による。 [完成判定](NewLang_v0_Completion_Design.md)

### DI-042 — Pank V-1.0 の凍結に向けた経路整理と完成分母

整理元は #2254 の `39e28726944a1d6044d8360937585b49336e98ca`。以下の過去版・採用記録は履歴証拠。この裁定時の条件は [Pank V-1.0](https://github.com/wakairo/NewLang_Compiler/blob/spec-v-1.0/docs/reference/NewLang_v0_spec.md) の本文による。 [C scope](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-7694865176)

| 旧経路 | 裁定 | 普通の経路と残す観測 |
| --- | --- | --- |
| §3.2 の H 一回確保 | 一般則に包含 | §3.2a の成功 grant、実元と同じ Domain・解放。別 origin／終了済み root は拒否。 [固定例](https://github.com/wakairo/NewLang_Compiler/blob/70b66f4c0155a8606d9e101597244a3dbbb38378/docs/reference/NewLang_v0_spec.md#L429-L549) |
| §3.2 の H 二回確保 | 一般則に包含 | 後続失敗時も、先行の実元を一度処理する。独立した backing・Domain の混同を拒否。 [固定例](https://github.com/wakairo/NewLang_Compiler/blob/70b66f4c0155a8606d9e101597244a3dbbb38378/docs/reference/NewLang_v0_spec.md#L550-L717) |
| §3.2b の 5 root・6 設定、全 live unlink、early end、retained live、同じ writer への二呼出し | 一般則に包含 | §§3.2b、16.3、17、18.1a、26 が各元、actual child、実旧値、Change・Reset、各正常出口を判定。回数や順序だけを理由とした拒否を取り除く。生きている別 membership は library の責務。 [固定例の一覧](https://github.com/wakairo/NewLang_Compiler/blob/39e28726944a1d6044d8360937585b49336e98ca/docs/reference/NewLang_v0_spec.md#L524-L534) |
| §10.1 の H 限定 checked 再貸出 | 一般則に包含 | 実 root、同一 Domain、各 mode の access、scope。write に必要な access を stability で代用できない。 |
| §16.1／§17.1 の登録済み Pair・二 u8・H+T の field 制限 | 一般則に包含 | 実 fixed child と strict type、Copy、貸出の scope と mode。ptr base・連鎖・partial move に拡張しない。 [固定例](https://github.com/wakairo/NewLang_Compiler/blob/spec-v0-draft17.50/docs/reference/NewLang_v0_spec.md#L5468-L5956) |
| §18.1b.1 の LiveTail 専用発行 | 一般則に包含、専用 issuer は Deferred | §16.3.7 の通常 carrier は正当に取得した実値を全体移転する。unlink 後も別の実 root と元の責務を維持する。 [旧 producer](https://github.com/wakairo/NewLang_Compiler/pull/207) |
| §18.1c.1 の known-empty adopter と take-back | 一般則に包含、専用 adopter は Deferred | 普通の closed sum の actual whole replace と displaced value の exhaustive match。新旧の実元、消費前の拒否、未処理の owner を照合する。 [旧 custody](https://github.com/wakairo/NewLang_Compiler/pull/215) |
| §18.1c.2 の adopter の実置換後に known None を消費する一腕 match | Deferred | 旧値を全体で受け、全 variant を覆う。実状態が Empty でも static non-Discardable は変わらない。 |
| §18.1c.2 の take-back 後に local known None を消費する一腕 match | Deferred | local の更新後も通常の exhaustive match と各正常出口の責務を適用する。 |
| §21.4a の一／二 original、単一 pattern、単一 byte producer、main 相対位置 | 一般則に包含 | 完結した明示適用型に対し、適格な式・全体分解・ordinary value-use を使う。厳密型・実名義 identity・実値・layout を保存。 [固定例](https://github.com/wakairo/NewLang_Compiler/blob/70b66f4c0155a8606d9e101597244a3dbbb38378/docs/reference/NewLang_v0_spec.md#L5699-L5774) |
| §21.4b の usize literal と配置数の特例 | 一般則に包含 | 同じ明示適用、実 usize 型と値域で検査する。切詰めや表現による同一視は拒否。 [固定例](https://github.com/wakairo/NewLang_Compiler/blob/70b66f4c0155a8606d9e101597244a3dbbb38378/docs/reference/NewLang_v0_spec.md#L5811-L5882) |
| §25.2b の一／二 Array・一箇所 Some の literal 構築 | 必要な公開構築を補う | 固定長・厳密な各要素型・記述順を条件に構築する。選んだ具体型を保持し、配列数・variant 数・producer の形を条件にしない。 [固定例](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec_history.md#L181-L222) |
| §25.2b の coupled read と Some-arm update | 一般則に包含、coupled spelling は Deferred | §25.9 の scoped span と actual bounds（この型では添字 4 未満）、Copy 後の §26 の match、§17 の ordinary state change。scope・元・状態を照合。 [固定例](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec_history.md#L229-L450) |
| C832 H read-root の contextual unchecked | 必要な局所前提を一般化 | §8.2 は実 exact-layout root の read に限る。真だが未証明の current root／Domain の対応を局所的に委ねる。実権限、access、scope、明示した責務は必須。 [旧裁定](https://github.com/wakairo/NewLang_Compiler/issues/1407#issuecomment-6870140584) |

**専用の実装の撤去（#2476、2026-12-27）。** [決定](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8110029281) · [範囲](https://github.com/wakairo/NewLang_Compiler/issues/2476#issuecomment-8110445086)

- **消した物：** コンパイラだけが知る型 `LiveTail`、それを受けるCHECKの検査、専用のC17の出力器と4つの入口。上の表の「専用 issuer」「専用 adopter」の実装に当たる。`LiveTail` は普通の名前になり、宣言が無ければ `P3-UNKNOWN-TYPE` で断る。プログラムが同じ3つの欄の `struct` を宣言すれば、一般の経路で動く。
- **失った範囲：** `Allocation` を持つ持ち主を `Option` に入れて待たせる形。§26.26a の外なので `OPTION-TYPE-PROFILE` で断る。残りは [試験の表](../tests/p2476/specialized/README.md) にある。
- **戻す時の条件：** この型や出力器をそのまま戻さない。失った形が必要だと分かった時は、先に §26.26a が許す持ち主の範囲を仕様で広げ、置き場所を取り違えたまま解放できないことを反例で確かめる。その上で、名前や形で見分けない一般の経路に実装する。入力は、断る試験として残した原本を使う。消す前の実装は [固定版](https://github.com/wakairo/NewLang_Compiler/blob/a5341244/src/checked_c_node.c) にある。

既存の正負の観測は変更しない。#2201 は元の12件の `NOT_RUN` を保持したうえで、旧戦略のみに依存する exact fixture を完成分母から除き、残る責務の検証手段を完成判定に記録する。 [旧観測](https://github.com/wakairo/NewLang_Compiler/issues/2201#issuecomment-7684449834)

### DI-043 — Pank Minus 0.9 の最終仕様整理

[最終整理のユーザー裁定](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-7699098142)。比較元と当時の規則は [Pank V-1.0](https://github.com/wakairo/NewLang_Compiler/blob/spec-v-1.0/docs/reference/NewLang_v0_spec.md) で固定する。

- **REPLACE**。§13.8 の旧 local-root read、固定 `u8` write、registered Pair の選別は、適格な実 lexical place とアクセス権限、§17.1 の fixed child による判定に統合する。exactly-once scope、ptr provenance、actual stability、ordinary write の非排他性、正常結果と surviving state の依存検査を維持する。 [旧裁定](https://github.com/wakairo/NewLang_Compiler/issues/108) · [旧 write 裁定](https://github.com/wakairo/NewLang_Compiler/issues/113)
- **KEEP／明示**。同型の `iN`／`uN` の六つの比較と、既に選ばれた `assert` の事実を、§§5.2、8.4、34.1、34.7 で揃える。値の真の前提と実 authority・責務・scope・Defined・EndRoot の機械的検査を区別する。新しい `unchecked`／`try_*`、構文、解析下限の選択を行わない。
- **REPLACE**。§21.4a の固定 `u8` field を必須とする条件を、既存の型・完結・layout の規則へ統合する。一つの Sized 仮引数、実引数 `u8`／`byte`／`usize`、名義 identity を保つ。
- **DEFERを明示**。§17.2 の ptr から field ptr への直接の公開操作と、§§21.2、23.1 の公開 layout query は将来用。内部の typed location derivation と target layout の照合は維持する。
- 旧版ラベルを規範の記述から取り除き、来歴・固定版へのリンクはここに保つ。旧版での到達結果は当時のまま保持する。


### DI-044 — Pank Minus 0.8 の最終規範修正

[ユーザー裁定](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-7699940430)。比較元は [Pank Minus 0.9](https://github.com/wakairo/NewLang_Compiler/blob/spec-minus-0.9/docs/reference/NewLang_v0_spec.md)。

- **KEEP／明示**。§13.8 の exclusive read loan の source operand は、Available で live な `LifetimeDomain` 型の直接 lexical local。compiler 管理の implicit authority を source から指名できない。
- **選択範囲の確定**。§17.4 に四操作の既存の意味論を軸にした一つの公開表を置く。適格な普通の ref・source の実 access を照合し、read と write、旧値を返す replace と旧値を終える store、same-place と distinct-place の swap を区別する。ref の取得経路に固有の whitelist を追加しない。
- **KEEP／DEFER**。既存の整数二項算術と型付き負数 literal を区別し、通常整数の単項マイナスと assertion 内の関数呼出しは Deferred。固定 Copy 積の field の一般集合は §16.4 に揃える。§18.1c の実責務 carrier の locator pointer は既存の使用を保持し、普通の Copy 積の field を拡張しない。
- 旧規範ラベルの来歴と固定観測は旧版に保持する。新しい構文、解析の下限、`unchecked`、`try_*` はこの裁定の範囲から外す。

<a id="di-045"></a>

### DI-045 — bool literal と短絡（Issue #2334）

この記録は、独立審査を経た保護 `main` が Pank Minus 0.7 を選択した時点で **ADOPTED** となる。候補は [#2335](https://github.com/wakairo/NewLang_Compiler/pull/2335)。
- **KEEP** 比較、厳密な型、普通の名前の字句 lookup、実型で解決する field／variant label（DI-001）と、[#2265 の短絡裁定](https://github.com/wakairo/NewLang_Compiler/issues/2265#issuecomment-7720305576) の静的検査・評価順。全項の適格性と、到達辺での演算前提は §§7.4、8.4、27.4 に規定する。
- **INTENTIONALLY REPLACE** 旧 [P13 #84](https://github.com/wakairo/NewLang_Compiler/issues/84) と [M #834](https://github.com/wakairo/NewLang_Compiler/issues/834#issuecomment-6379833647) の未束縛拒否、及び今回の旧候補の字句優先。`true`／`false` は §4.9 の `unit` と同様に周囲の ordinary 宣言で意味を変えない（§§6.2、21.8）。同名の普通の束縛を禁止し、label の位置は実型で決める。短絡項の公開範囲は §7.4 に列挙し、普通の直接 bool 呼出しを実際に到達した辺で評価する。assert の関数呼出し、bool literal pattern、数値からの真偽化は **DEFER**。 [core 綴りのレビュー](https://github.com/wakairo/NewLang_Compiler/pull/2335#issuecomment-7859714040)

<a id="di-046"></a>

### DI-046 — 数値型の core 綴り（Issue #2334）

この記録は、独立審査を経た保護 `main` が Pank Minus 0.7 を選択した時点で **ADOPTED** となる。候補は [#2335](https://github.com/wakairo/NewLang_Compiler/pull/2335)。
- **KEEP** DI-041 の型付き十進 literal、厳密な型と値域、§5.6 の値保存と `byte`／`u8` の相互変換。
- **INTENTIONALLY REPLACE** [同綴りの ordinary 宣言との競合](https://github.com/wakairo/NewLang_Compiler/issues/2265#issuecomment-7702426649)。旧候補の「decimal では型、通常引数では同名 callable を先に探す」分岐に代わり、§21.8 に列挙する型綴りを ordinary 宣言・束縛から外す。相互変換の両方向を同じ規則で読めるよう `byte` も含める。§§5.6、6.1 が引数形から literal 又は変換を決める。従来の同名宣言の置換を許容し、型、値域、値、label namespace を個別に検査する。

<a id="di-047"></a>

### DI-047 — 固定 Copy Array の公開値境界（Issue #2334）

この記録は、独立審査を経た保護 `main` が Pank Minus 0.7 を選択した時点で **ADOPTED** となる。候補は [#2335](https://github.com/wakairo/NewLang_Compiler/pull/2335)。
- **KEEP** DI-016／027–029／040／042 の固定領域・要素・実貸出の区別、実 target layout、§25.2a の全体値消費、§25.9 の lexical span を通る明示アクセス。
- **INTENTIONALLY REPLACE** 要素型と長さを `Array<Option<u8>,4>` に固定した公開構築。具体的で完結した storable・Sized・Copy の `T`、固定長 `N`、厳密型の全初期化を共通条件にする。ordinary local、Copy、普通の by-value parameter／result を同じ値規則で扱い、別配置と実 child・依存を保持する。個別型だけに値渡しを加える案では同じ性質を持つ他の固定 Array を区別する根拠がない。 [Array の裁定候補](https://github.com/wakairo/NewLang_Compiler/issues/2265#issuecomment-7838982602)
- **DEFER** non-Copy Array の新規公開構築・普通の値境界、追加 field と generic の位置、一般の ref／span 署名。規範は §§18.1、25.2b、25.9、34.6 に置く。

<a id="di-048"></a>

### DI-048 — 全体分解で受け取る名前を変える形（Issue #2489）

- **決定：** オーナー、2026-12-24。`field_name: binding_name` を §16.1 に選ぶ。 [決定と条件](https://github.com/wakairo/NewLang_Compiler/issues/2489)
- **#2405 との関係：** 同じ構文は [#2405](https://github.com/wakairo/NewLang_Compiler/issues/2405) で見送った。理由は「分けて移せば書ける」で、再検討の条件は「今の書き方が不合理になる実利用例」だった。 [#2466 の独立例4件](https://github.com/wakairo/NewLang_Compiler/issues/2477#issuecomment-8033535472) で、消費済みの名前との重なりにより正しい内容が止まり、オーナーが採用を決めた。
- **KEEP：** 全fieldを1回ずつ、RHSは一度、全体の消費、一括の導入、部分移動なし、束縛名は fresh。消費済みの名前の再束縛は拒否のまま。
- **INTENTIONALLY REPLACE：** §16.1 の「renaming はこのformに含めない」。
- **DEFER：** rest、入れ子のパターン、`_` による破棄、`match` の中での積の分解。

<a id="di-049"></a>

### DI-049 — 普通の関数の span 仮引数（Issue #2491）

- **決定：** オーナー、2026-12-24。固定 Array から借りた範囲を、普通の関数の引数に書けるようにする。 [決定](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8048546212) · [要素を絞った文案](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8039347413) · [反例の検討](https://github.com/wakairo/NewLang_Compiler/issues/2495#issuecomment-8048627943)
- **旧規則との関係：** span が関数の引数になれること、返せないこと、保存できないことは、旧 Draft 17.49 §25.11 から意味として決まっていた。書ける source の位置だけを、ここで選ぶ。 [旧規則との照合](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8048459406)
- **KEEP：** DI-035／040／047 の、範囲は持ち主ではないこと、metadata から権限が生じないこと、暗黙の配列変換が無いこと、`write` が排他でないこと。
- **INTENTIONALLY REPLACE：** §§25.2b、25.9、34.6 と DI-047 の「span の仮引数は Deferred」。`Option<span<mode,T>>` は、範囲が無いことと長さ0の範囲を区別する C の契約のため、仮引数に限って選ぶ。
- **狭くした所：** 要素から直和と `ptr` を除く。直和の payload が書換えで終わる反例を、型で避けるため。payload の中の固定 Array 由来の範囲も渡せない。どちらも、後で緩めても書けていたプログラムは変わらない。
- **DEFER：** 範囲を返す、保存する、`if`／`match`／`loop` で選び又は運ぶ形、generic の span 仮引数、直和と `ptr` を要素に持つ範囲、動的な持ち主からの範囲。

<a id="di-050"></a>

### DI-050 — 実行時の長さの配列 `HeapArray`（Issue #2491）

- **決定：** オーナー、2026-12-24。実行時に長さが決まるバッファを足す。既定はゼロ埋め。詳細は現時点の知見で決め、旧 v0 から外したものを戻す時に問題にならないことを条件とする。 [決定](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8048683371) · [最小形の文案](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8053104261) · [第11回の範囲](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8057747451)
- **旧規則との関係：** 旧 Draft 17.49 §15 の動的領域の持ち主のうち、全要素が常に live な場合に、初めて source の形を与える。旧 §25.10 が `unchecked` の利用者に求めた条件は、型と貸出の規則で満たす。 [旧規則との照合](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8048459406)
- **KEEP：** 長さの記録は権限を生まない（DI-035）。範囲は持ち主ではない（DI-040、049）。長さ0の `Storage` は作らない。黙った解放は無い。
- **INTENTIONALLY REPLACE：** DI-035 と §§15、25.10、34.6 の「動的な持ち主とそこからの範囲は Deferred」を、`HeapArray` についてだけ開く。一般の claim、receipt、custom backing は Deferred のまま。
- **狭くした所：** `HeapArray` 自身とそれを内包する型の、参照越しの置換（ref の出所によらない。 [反例](https://github.com/wakairo/NewLang_Compiler/issues/2508#issuecomment-8057837915) ）、直接の ref の仮引数、`Option<HeapArray>` の field、`Option<HeapArray>` 以外の直和（`HeapArray` を持つ積の `Option` を含む）、borrowed match、loop parameter、要素への `ptr`。どれも、後で緩めても書けていたプログラムは変わらない。
- **DEFER：** field の `replace`、伸長（`resize`）、埋めない確保（`HeapPrefix`）、確保器の選択、generic、heap root への配置。
- **§25.8 の明記：** 型を書いた `Option<span<read,T>>::Some(…)` の中身に、`span<write,T>` を弱めて使える。 [裁定](https://github.com/wakairo/NewLang_Compiler/issues/2503#issuecomment-8056330309)

<a id="di-051"></a>

### DI-051 — C から Pank を呼ぶ入口 `export(c)`（Issue #2491）

- **決定：** C 裁定、2026-12-25（第12回）。C との混在運用のため、C から呼べる最小の入口を足す。本格的な FFI は Deferred のまま。 [裁定](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8066842965) · [依頼](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8066860488) · [調査](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8053152480)
- **KEEP：** native の並びを C の ABI に合わせない（§31）。外部の領域を safe な `BackingRegion` に昇格しない（§3.1）。普通の関数は隠れた前提を持たない（§20.4）。範囲は持ち主ではない（DI-040、049）。
- **INTENTIONALLY REPLACE：** §§31、34.6 の「公開の FFI は Deferred」を、この入口についてだけ開く。
- **`NULL`：** 既定は `Option`。`nonnull` は作者が書く前提で、破れれば止まる。`Option` の範囲では、`NULL` なら長さを見ずに `None` とする。`NULL` の時に長さを無視する既存の契約（zlib の `adler32`）を保ち、確保に失敗した番地と元の長さが来ても、作者の書いた `None` の処理に入るため。
- **確認を消さない：** 境目の値は Pank の外から来るので、`contracts=assume` の対象にしない。
- **重なりと番地の並び：** 番地で決まるので、型が違っても確かめる。呼び元のある Pank の関数では呼出しごとの検査が断る形を、入口では実行時に止める。 [反例](https://github.com/wakairo/NewLang_Compiler/issues/2516#issuecomment-8066940544) 同じ要素型の `span` どうしだけは、§25.11 が重なりを許すので止めない。
- **開けておくもの：** `export(c)` の括弧は、ほかの言語のために空けてある。内部の `Option` や `span` の並びは公開しない。
- **DEFER：** 並びを約束した積、持ち主の受渡し、Pank から C、`NULL` のありうる `ref<write,…>`、`NULL`と0の組を長さ0とみなす印、C の名前の指定。

<a id="di-052"></a>

### DI-052 — 要素をまとめて写す `copy_elements`（Issue #2491）

- **決定：** C 依頼、2026-12-25（第12回）。採否は入口（DI-051）と独立に決める。 [依頼](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8066860488)
- **旧規則との関係：** 旧 Draft 17.49 には、生の `Storage` の `copy_raw_bytes`（§24.2）だけがあり、型のある範囲をまとめて写す操作は無かった。引数の順（先、元）と、重なりを許す意味をそろえる。
- **長さは等しいことを求める：** 短い方に黙って合わせると、写し残しに気付けない。同じ `n` で切った二つの範囲なら、大小の比較より簡単に示せる。
- **重なりは一つの操作で許す：** 重ならないことの証明を求める別の操作は、必要が測れるまで足さない。
- **KEEP：** 直和と `ptr` を要素に持つ範囲、`HeapArray` の移転には使えない。`noalias` を導かない（§25.11）。
- **DEFER：** 同じ値で埋める操作、`src` の事実の引継ぎ、直和の要素。

<a id="di-057"></a>

### DI-057 — Pank から C の関数を呼ぶ宣言 `extern(c)`（Issue #2531）

- **決定：** オーナー、2026-12-26。本格的な FFI より先に、呼出しと、中を見ない C の型だけを足す。 [決定](https://github.com/wakairo/NewLang_Compiler/issues/2531#issuecomment-8080748100) · [第14回の範囲](https://github.com/wakairo/NewLang_Compiler/issues/2531#issuecomment-8087137607) · [反例](https://github.com/wakairo/NewLang_Compiler/issues/2531#issuecomment-8080791717)
- **KEEP：** native の並びを C の ABI に合わせない（§31）。署名は意味の要約ではない（§13.5c）。保持、非同期の呼び返し、`longjmp`、持ち主の暗黙の移転は許さない。
- **INTENTIONALLY REPLACE：** DI-051 と §§31、34.6 の「Pank から C は Deferred」を、この宣言についてだけ開く。
- **`unchecked` は宣言に1つ：** 約束を引き受けた所を、宣言だけで数えられるようにする。呼ぶ所は普通の関数と同じ形なので、C の関数を後で Pank に移しても、呼ぶ所は変わらない。
- **`read` の事実を残す：** 渡していない所と `read` で渡した所の事実は、作者の約束に頼って残す。`write` だけを捨てる。
- **重なり：** 呼ぶ直前に確かめて止める。`restrict` のある C の関数へ渡せるように、同じ要素型の範囲どうしも除かない。大きさの分からない C の型は、先頭の1バイトとみなす。途中を指す引数は見つけられないので、人の約束に残す。
- **番地を覚えない、寿命を終えない：** C の型でも緩めない。緩めると、後で C の持ち主を足した時に、覚えた先が解放される。
- **C の側の綴り：** C では名前を選べないので、`read` のような名前が組込みを隠さないように、別に書けるようにする。
- **DEFER：** C に初めて埋めさせる範囲（[案](https://github.com/wakairo/NewLang_Compiler/issues/2531#issuecomment-8082194531)）、C が返す借り物、C の持ち主、`NULL` のありうる C の型、`cstr`、呼び返し、`struct` の欄。

<a id="di-058"></a>

### DI-058 — 失敗した後の持ち主を、直和で運ぶ（Issue #2533）

- **決定：** C 依頼、2026-12-26（第14回）。関数が失敗した後に、だれが持ち主で、だれが片付けるかを、型だけで読めるようにする。 [依頼](https://github.com/wakairo/NewLang_Compiler/issues/2533)
- **KEEP：** 直和に特別な所有権の規則を置かない（§26.2）。Copy と Discardable は型だけで決まる（§26.4）。合流のための特別な状態を作らない（§26.25）。黙った解放は無い。
- **INTENTIONALLY REPLACE：** DI-050 の「`Option<HeapArray>` 以外の直和（`HeapArray` を持つ積の `Option` を含む）は Deferred」を、値として流す位置についてだけ開く。
- **新しい条件を足さない：** 「現在の variant の責務を、そのまま運ぶ」の一文と、既存の消費、合流、退出の規則だけで決める。持ち主の種類は、§26.26a の「持ち主の値」の一か所で数える。後で種類を足す時は、そこに加える。
- **`Allocation` などの権限：** §26.1 が前から payload に挙げている。元の領域との対応を腕ごとに保つ別の検査（§§18.1d–e）が要るので、この決定では広げない。
- **DEFER：** 貸出しと borrowed match、参照越しの置換、field、loop parameter、固定 Array の要素、generic、直和の入れ子、`Result`。

<a id="di-059"></a>

### DI-059 — `HeapArray` の持ち主の入替え（Issue #2560）

- **決定：** オーナー、2026-12-27。くり返しの中で伸びる配列を書けるように、`ref<write,HeapArray<T>>` 越しの `replace` を選ぶ。将来の `realloc`／`resize` を妨げないことを条件とする。 [決定](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8110029281) · [2案の比較](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8096085388) · [文と確かめたこと](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8110554015)
- **旧規則との関係：** 旧 Draft 17.49 §15.2 は、伸長の途中で失敗したら、古い状態へ戻すか、新しい状態を確定することを求める。§3.2c の「起きなかった経路」は、同じ向きである。
- **KEEP：** 黙った解放は無い。範囲は持ち主ではない（DI-040、049）。関数を越える効果は、呼出しごとに実際の place へ当てはめる（§13.5b）。
- **INTENTIONALLY REPLACE：** DI-050 は、借りた範囲が残っていないことを示す検査が無いので、`replace` を外した。その検査の条件を §3.2c に書き、`HeapArray` そのものの place についてだけ開く。
- **操作の名前に掛けない：** 規則は「入替えを起こしうる操作」に掛ける。写すことも、別の番地も求めない。同じ番地のまま伸縮する操作は、成功すれば同じ失効、失敗すれば元のまま、として表に1行足せる。
- **選ばなかった案：** くり返しの変数で持ち主を回す形。検査は小さいが、`ref` で受けた配列を伸ばす関数を書けない。
- **DEFER：** 伸長と再確保、`store`、`swap`、`HeapArray` を内包する型の入替え、直接の ref の仮引数、loop parameter（後で DI-068 が選んだ）。

<a id="di-060"></a>

### DI-060 — Copy な直和への `ref` を受ける普通の関数（Issue #2560）

- **決定：** オーナー、2026-12-27。審査ずみの範囲で §26.14a に選ぶ。 [決定](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8110029281) · [審査](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8096144896)
- **旧規則との関係：** 旧 Draft 17.49 §13.5c は、`ref<write,Option<T>>` の仮引数へ実際の place を当てはめる例を持つ。その形を、Copy の直和に限って source に選ぶ。
- **KEEP：** borrowed match と payload の失効（§§26.14–18）。`ref` は排他を意味しない。旧値を返す保管先（§18.1c）と、持ち主を運ぶ直和（DI-058）は変えない。
- **重なりを仮定しない：** 型が違っても、一方が他方の payload の中を指しうる。同じ場所か分からない呼出しは、同じ場合と違う場合の両方で安全な時だけ通す。
- **payload の `ref`：** 腕の終わりまで live と扱ってよい（§13.5a）。後で短くしても、書けていたプログラムは変わらない。
- **DEFER：** non-Copy の直和、範囲、`ref`、`ptr<T>`、固定 Array を運ぶ直和、generic 関数、C との境目。

<a id="di-061"></a>

### DI-061 — 1つの式に並べる演算、`!`、`assert` の中の式（Issue #2560）

- **決定：** オーナー、2026-12-27。 [演算の順](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118215312) · [`!`](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118266863) · [`assert`](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118323510) 。商で確かめた積（§34.7）は [Cの裁定](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118386818) 。
- **旧規則との関係：** 旧 Draft 17.49 §8.4 は、`assert` の式に観測できる副作用が無いことを求める。§8.4 の一覧は、その範囲の中にある。
- **KEEP：** 記述順の評価、途中の計算ごとの前提（§7.1）。式をまとめる丸かっこは足さず、`{ }` を使う。
- **選び方：** 言語で共通の順だけを採り、割れる所は `{ }` を必須にする。`assert` は書ける物の一覧で定め、後で一覧に足しても今の source が壊れないようにする。
- **DEFER：** `assert` の中の型の変換、shift、`mN` の計算、要素の読出し、`len` のほかの呼出し。負の `x` や `a` についての積の範囲。

<a id="di-062"></a>

### DI-062 — 循環する関数の呼出しの下限と、深さの上限（Issue #2557）

- **決定：** オーナー、2026-12-27。 [裁定](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8120690124) · [文と比較](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8120491085)
- **旧規則との関係：** 旧 Draft 17.49 §§13.5c、18.1 も再帰を禁じず、解析の精度の問題として扱う。意味論は変えず、§34.8 の下限を広げる。言語の意味に足すのは §29 の深さの上限だけである。
- **KEEP：** 呼出しの意味（§13.5c）。仮引数どうしが重ならないとは仮定しない。停止の証明は、この版では求めない。再帰が停止することを、ほかの規則の前提にしない。
- **選び方：** 深さの確認を約束にすると後で外せないので、上限を置いてよいとだけ決める。数え方を選ばず、関数の番地を渡す形を後で縛らない。
- **DEFER：** `ptr` でつないだ木、持ち主、`LifetimeDomain` を渡す再帰。本体から得る関係を使う証明。停止の証明（オーナーの将来の理想は、くり返しと再帰が停止することを証明し、できなければ断れること）。C を通って戻る輪の深さ。

<a id="di-063"></a>

### DI-063 — スタック領域の枯渇とメモリ安全性（Issue #2557）

- **決定：** オーナー、2026-12-28。 [指示と文案](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8135709236)
- **旧規則との関係：** 旧 Draft 17.49 は、スタックの枯渇を書いていない。新しい機能ではなく、書き漏れとして errata（E6）に入れる。
- **KEEP：** A17 の深さの上限。循環する呼出しの決まりで、診断 trap で止まる。E6 はプログラム全体の要件で、止まり方を問わない。
- **選び方：** 守る結果だけを決め、方法は実装に任せる。MMU の無い環境や、直接に機械語を作るバックエンドが、別の方法を選べる。環境の条件は、仕様でなく [適合の文書](NewLang_Stack_Safety.md) に書く。
- **DEFER：** 最後まで実行できることの保証、停止の証明、使用量の上限を source に書く構文。

### DI-064 — `consume_array` を、non-Copy の要素を持つ Array と一緒に戻す（Issue #2560）

- **決定：** オーナー、2026-12-28。 [決定](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8151781184) · [案と影響](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8151593993)
- **旧規則との関係：** Draft 17.2 で、Array の全体を消費し、破棄できない要素を一度ずつ処理する操作として入った（Draft 17.49 §25.2a、DI-008）。Draft 17.50 で、公開 source に選んだ（DI-040）。non-Copy の要素を持つ Array の構築は、その時も選ばれなかった。操作だけが選ばれ、それが要る値を作れない。
- **KEEP：** §25.2a と §§19.2–19.5 の意味条件。途中まで取り出した Array を、利用者に見せない。
- **DEFER：** 公開 source。non-Copy の要素を持つ Array の構築を選ぶ時に、一緒に選ぶ。
- **理由：** 今の版では、これが要る値を作れない。残しても、できることは増えない。貸出しと同じ形の `{ |x| … }` に、「ちょうど1回」と「要素の数だけ」の2つの意味を持たせることになる。

<a id="di-065"></a>

### DI-065 — 真偽が分からない `ptr` を渡す呼出しと、`unchecked ref_from_ptr` の約束（Issue #2557）

- **決定：** C、2026-12-28。 [裁定](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8151960097) · [決まりの文](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8151941425) 。§8.2 と §20.4 の文は変えない。
- **旧規則との関係：** DI-023 は、選ばれたノード1つの read だけを source に選んだ。旧 Draft 17.49 §8.2 も、`ptr` をどこで得たかは限らない。関数の仮引数とくり返しで運ぶ `ptr` は、その範囲の中にある。
- **決まり：** 呼ぶ所で偽と分かる `ptr` は断る。分からない時は受理し、「この呼出しは、何行目の約束に頼る」と記録する。引き受けた事は、証明に変えない。
- **KEEP：** 守る責任は、`unchecked` を書いた関数の作者にある（§20.4）。書込み、値の一部、中身の借りは、これからも証明が要る。
- **期限：** 呼ぶ所で真偽が分からない `ptr` を受理して記録する決まりは、`ptr` を渡す呼出しがすべて同じプログラムの中にある間に限る。モジュール、別々のコンパイル、`ptr` を外へ出す形のどれかを入れる時は、先に `requires fn` か、欄を書ける関数を限る仕組みで閉じる。
- **DEFER：** `requires fn`（§20.2）、`unchecked` のブロック、書込みの `unchecked`、`ptr` を渡す再帰。

<a id="di-066"></a>

### DI-066 — 持ち主や自分への link を持つ積を、別の積の field に置く（Issue #2662）

- **決定：** C、2027-01-01。errata E9。 [裁定](https://github.com/wakairo/NewLang_Compiler/issues/2662#issuecomment-8270134835) · [借り方と直和](https://github.com/wakairo/NewLang_Compiler/issues/2662#issuecomment-8270291389)
- **旧規則との関係：** 旧 Draft 17.49 §4.5 は、Copy と Discardable を field の型から導く。旧 §16.4 は、再帰の積と affine な値の field を選ばなかった。`HeapArray<T>` は旧版に無い。責務を型から導く規則は同じで、置ける型だけを足す。
- **KEEP：** 取り出すのは全体分解だけで、field だけの消費は無い（§§3.2c、16.1）。黙った解放は無い。`ptr` を写しても、指す先の権限は増えない。
- **選び方：** field に置けるか、借りられるか、直和で運べるかは、型の種類で決め、深さや個数で決めない。内側の積を参照越しに入れ替える形は、前から選ばない（§3.2c）。
- **DEFER：** Copy の積の field の直和、`ptr`、Array（§16.4）。`Allocation`、`Storage`、`LifetimeDomain` を持つ積の field。

### DI-067 — 各辺が渡す完結した持ち主から一つを選ぶ（Issue #2657）

- **決定：** オーナー、2027-01-01（[腕の中で作る・変える・組み直す3形](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8281066126) ）と C（[MATCH・`break`・`continue`・`return`](https://github.com/wakairo/NewLang_Compiler/issues/2657#issuecomment-8281433395) ）。errata の追加 A19。
- **旧規則との関係：** 旧 Draft 17.49 §18.1e、DI-034、DI-036 は、異なる live root の選択、general MATCH／loop result、腕の中での構成を DEFER とした。2026-12-27 の採用は、`if` の腕の末尾で、元のまま渡す形だけだった。その線は、当時のコンパイラが受理した形に合わせた物で、意味の上の理由は無い。§27.5 の transformed carry は、前から、受け取った物を消費して新しい物を次の周へ渡すことを正しいとしていた。
- **INTENTIONALLY REPLACE：** 許す形の一覧を、1つの規則に替える。各辺が渡す package が、その辺で完結しているか（同じ live root の `ptr`・`Allocation`・`LifetimeDomain` の対応と、一つの責務）だけを問う。
- **KEEP：** 責務は一つ。黙った解放は無い。別の辺の部品を混ぜて権限を作らない。条件と由来の相関で、選ぶ前の `ptr` が生きていると示すことは、下限の外。
- **数え方：** 元が何人かは `Allocation` で決まる。選ぶ前の `ptr` が使えるかは、live root が同じかで決まる。片方の辺だけが同じ領域に作り直すと、`Allocation` は一つでも root は二つある。
- **Domain：** 持ち主の Domain は、包みの外の live root も治められる。くり返しの始めで「完結した」とだけ仮定すると、外の root を残して Domain を終えるプログラムを通す（Fの反例、[#2657](https://github.com/wakairo/NewLang_Compiler/issues/2657#issuecomment-8281571437) ）。だから、治める root が自分の物だけであることを、entry と全ての continue で示す。
- **後の拡張への影響：** くり返しは、各周の始めに一つの完結した package とだけ仮定する帰納で足りる。周をまたぐ相関を後で足しても、この規則は変わらない。
- **下限を広げない所：** 一つの package が二つ以上の live root を持つ場合と、package の Domain が外の live root も治める場合は、前から約束していた形（IF の前からある物を、腕の tail から元のまま渡す）だけを下限に残す。意味は同じ規則のままで、証明を約束する範囲だけの話。
- **DEFER：** 既存の確保操作のほかによる core grant の発行、消費した責務を戻す形。

### DI-068 — `HeapArray` を `loop` の仮引数で運ぶ（Issue #2688）

- **決定：** オーナー、2027-01-02（ [承認](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8297713164) ）。文と、積を含める読みは C（ [採用](https://github.com/wakairo/NewLang_Compiler/issues/2688#issuecomment-8297929758) 、 [確定](https://github.com/wakairo/NewLang_Compiler/issues/2688#issuecomment-8298013050) ）。errata の追加 A20。
- **旧規則との関係：** 旧 Draft 17.49 §27.5 の transformed carry は、受け取った non-Copy の値を消費し、同じ型の新しい値を次の周へ渡すことを正しいとしていた。`HeapArray<T>` は旧版に無い。§3.2c が loop parameter を Deferred とした、その一語だけを外す。
- **KEEP：** 責務は一つで、長さ0でもある。黙った解放は無い。貸出中の持ち主は渡せない。
- **長さ：** 次の周の始めに使えるのは、entry と全ての `continue` で成り立つ事実だけ。同じ名前を渡していても、周の中で入替えが起き得たら、持ち主は別とみなす（Fの指摘、[#2688](https://github.com/wakairo/NewLang_Compiler/issues/2688#issuecomment-8297974323) ）。
- **選び方：** 裸の `HeapArray` と、それだけを責務に持つ積を分けない。§26.26a と DI-066 と同じく、型の種類で決め、深さと個数で決めない。
- **DEFER：** `Option` と利用者の直和を `loop` の仮引数にする形（§26.26a）。仮引数どうしの数の関係（`used` は長さ以下、など）を、周をまたいで示す約束。

### DI-069 — 要約に書かれていないことの読み方（Issue #2698）

- **決定：** C、2027-01-02（ [採用](https://github.com/wakairo/NewLang_Compiler/issues/2698#issuecomment-8304111493) 、 [例と対応](https://github.com/wakairo/NewLang_Compiler/issues/2698#issuecomment-8304103525) ）。errata の追加 A21。
- **旧規則との関係：** 旧 Draft 17.49 §28.8 は、運ぶ情報の種類を挙げるだけで、読み方は書いていない。§13.5b の「empty set は no caller-visible invalidation」は同じ文のまま残し、同節の種類についてだけの文だと書き足す。
- **防ぐ誤り：** 確保を書いていない記録から「確保しない」と読むこと。呼ぶ側や呼出し先のCの約束を落として「証明した」と読むこと。どちらも main `5c39e197` の要約の記録で起こせる。
- **KEEP：** 要約の不足は利用者の誤りにしない（§28.9、errata E8）。要約の保存の形式と、版の間の互換は約束しない。
- **将来の設計意図：** 表現を封止する時は、観測（「長さ」など）に名前を付け、表現との対応を実装の側で示す。順序を問う時は、出口ではなく、作用が起きた時の状態を記録する。借りた物を返す時は、元、範囲、権限、期間を組にする。今の版は本体で検査できるので、どれも選ばない。

### DI-070 — 受け取った `ptr` を、関数の中で `loan_read_ptr` で借りる形（Issue #2596）

- **決定：** オーナー、2027-01-02（ [裁定](https://github.com/wakairo/NewLang_Compiler/issues/2596#issuecomment-8302619414) ）。errata E11。
- **旧規則との関係：** 旧 Draft 17.49 §13.8 は、借りる条件を今と同じに書くが、仮引数には触れない。KEEP し、下限に入らないことだけを書く。仮引数の `ref` から作った `ptr` も、先が局所の変数かヒープの根かを関数の中で言えないので、同じに扱う（ [F](https://github.com/wakairo/NewLang_Compiler/issues/2698#issuecomment-8305178757) ）。
- **DEFER：** この形を下限に入れること。意味の上では正しい形なので、後で選んでも、今のプログラムは壊れない。
- **理由：** 呼ぶ側で借りて `ref` を渡す形で、今も書ける。`ref` なら、前提が関数の型に出る。入れると、`ptr` の先が局所の変数かヒープの根かを、関数の前提に持たせることになる。
