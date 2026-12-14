# NewLang v0 仕様書

> 正本と版の確認方法は [CURRENT_SPEC](CURRENT_SPEC.md) を参照してください。
>
> この文書は、NewLang v0 コンパイラを実装し、設計をスクラップ・アンド・ビルドするための仕様書である。
> ISO 規格相当の網羅性・厳密性・用語整備を目標としない。
>
> v0 で最も重要なのは、**実装可能な意味論の核を明示し、設計上の仮定を検証可能にすること**である。
> 表面構文は、意味論が確定している場合でも暫定でよい。

## 0. 文書の読み方

この仕様書では、項目を次の状態で扱う。

- **Fix**: v0 の意味論として採用する。
- **Provisional**: v0 実装で試すが、実装経験により変更してよい。
- **Deferred**: v0 の対象外。将来仕様で検討する。
- **Open**: v0 コンパイラの実装前または実装中に詰める必要がある。

コード例は原則として概念記法であり、最終構文を固定しない。

v0 の各規則では、正当な実行を定める**意味論**、ordinary safe な経路に対してコンパイラが保つ**静的保証**、保証に必要な事実のうち v0 で扱う**解析能力**、および**精度不足の扱い**を区別する。既に評価した Copy 値を別の不変束縛で使う場合など、解析能力は構文名ではなく、値・状態・権限の対応で定義する。証明範囲を段階的に広げる順序と証拠、実測した到達範囲は [v0 完成判定の設計](../NewLang_v0_Completion_Design.md) に記録する。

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
occupancy と alias analysis の non-alias 根拠として用いてよい。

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

ordinary typed allocation の source は §3.2a に従う。一般の allocator API の semantic model は:

```text
allocate(size, align)
    -> (Allocation, Storage)
```

相当の成功結果を想定する。

成功時には fresh な BackingRegion に対する唯一の `Allocation` と、その全範囲を覆う raw `Storage` を返す。
失敗時には新たな BackingRegion や権限を返さない。その経路ですでに利用者が持つ権限は利用者に残る。
型 `T` を置くための一つの backing を得る場合、成功した範囲は target の `sizeof(T)` と一致し、`alignof(T)` を満たす。
この条件は、一つの型付き slot に使う公開された論理的な grant の範囲に適用する。allocator の物理的な確保単位、配置戦略、利用者による Domain の粒度や有効な解放順を指定しない。

v0のsafe `Storage` claimは§3.3によりnon-emptyである。
従ってこのconceptual success transitionが`Storage`を返す場合、requested / resulting range sizeは1以上でなければならない。
zero-size allocation requestをlibrary / allocator APIがどのように表現・short-circuit・失敗扱いするかは
そのsurfaceの責務であり、zero-length `Storage`をmintして解決してはならない。

§3.2a の typed allocation failure は既存の `Option<OneBacking>` で扱う。一般 allocator の `Result` 等の選択は別途扱う。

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
この source を ordinary exact-layout 経路で使う条件は §3.2a、§13.8 に従う。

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

## 3.2a exact-layout root の ordinary source

現行の型規則で既に source から表現でき、対象上で完全な storable layout と正のサイズを持つ、completed Sized かつ Discardable な型 `T` にこの経路を適用する。対象の size・alignment と値の有効な表現を確定できることを要する。名前、メンバー数、ポインタリンクの有無や allocation のソース位置は適格性に使わない。新しい型の宣言や構成の適格性は各型の規則で決める。本節の経路では §3.2 の H 専用の型・位置・順序の制限に本節が優先する。従来の H 経路と、後続節で選んだ H 専用の構成は、その適用範囲で引き続き使える。

### 確保、失敗と全体の受取り

次の実ソースは §3.2–3.4、§13–14 の状態遷移を使う。

| ソース | 実行に必要な対応と結果 |
| --- | --- |
| `try_allocate_one<T>()` | target の `sizeof(T)` と `alignof(T)` で失敗可能な確保を行い、`Option<OneBacking>` を返す。実際に成功した場合にだけ、別の live backing と重ならない fresh な BackingRegion に対する一つの `Allocation` と、同じ元の公開範囲全体の raw `Storage` を返す。この成功境界が、その論理範囲の target 上での ordinary read/write access を成立させる。型が分かるだけではこのアクセス権限を得ない。 |
| `let OneBacking { allocation, raw } = grant;` | 実際の `Some` が渡した全体を一度消費し、同じ元の `Allocation` と raw `Storage` を別々の束縛に受ける。§18.1d–e で認める再束縛、relay、IF／Return を経た同じ全体も受け取れる。 |
| `into_slot<T>(raw)`／`erase_slot<T>(empty)` | `into_slot` は §3.4 の exact range、alignment、raw occupancy を確認して空 slot を返す。`erase_slot` は実際に得た空 slot を全体で消費し、同じ範囲の raw claim を返す。 |
| `lifetime_domain()`／`finalize_domain(life)` | fresh な Domain を得る。終了時は実 Domain に属する live root や依存する live capability が無いことを確認して、その Domain を消費する。 |
| `initialize(empty, value, stable)` | 当該 `slot<T>` を消費し、実値を通常の value-use で受け取る。`stable` が貸す実 Domain の下で fresh な root を開始して `ptr<T>` を返す。§14.1 の target write access を要する。 |
| `destroy(p, ending)` | `p` が指す live root と同じ実 Domain の排他的 read capability を用いて §14.3 の EndRoot を行い、同じ置き場所の空 slot を返す。 |
| `deallocate(allocation, raw)` | 実 `Allocation` と、同じ live BackingRegion を全て覆う raw `Storage` を一度ずつ消費する。live root、空 slot、重なる claim や競合する依存が残る範囲は解放できない。 |

`None` は新しい root、BackingRegion の責務、Slot、Domain を呼出側へ渡さない。boundary の途中で取得した resources はその boundary が戻る前に回収し、すでに呼出側が持つ責務は caller に残る。通常の `try_allocate_one<T>()` の失敗は trap ではない。生じた grant は既存の §26 の exhaustive な by-value MATCH で取り扱う。実 `Some` の `OneBacking` は当該 unit 内で同じ core nominal identity を持つ二項の non-Copy／non-Discardable package とする。Some の型付き成功は、まだ実 `T` が live であることを示さない。`Some(_)` で責務を破棄できない。

正確な `slot<T>` への変換は実 claim の範囲・配置で決まる。確保時に型引数を使ったことだけで別の claim や型の適合を仮定しない。公開範囲の外側の allocator private capacity、header、rounding は target 側の契約に従う。利用者は各 grant の使用・分岐、Domain の粒度、適法な解放の順を選ぶ。型付き初期化前の whole raw grant は該当権限でそのまま解放できる。型付き開始後に解放するときは、実その root を終了して同じ全範囲を回収する。ある root の終了、別個の Domain の終了及び対応する backing の解放の順は、各実際の依存で判断する。非 Discardable な型の `take` とその既選択の受取りは §14.2／§27.1a に従う。新しい take の貸出外への複数結果受取りはここで選択しない。

### 既存の名前解決と貸出

`try_allocate_one<T>`、`into_slot<T>`、`erase_slot<T>` の明示した型引数つき形はこの経路の primitive operands を解決する。`T` の選択は ordinary 型名と既存の型適用規則に従う。普通の call に見える `lifetime_domain`、`initialize`、`destroy`、`finalize_domain`、`deallocate`、`ref_from_ptr`、`ptr_from_ref`、`read`、`replace` は同じ名前に見える lexical binding があれば §21.8 に従って解決する。それが無い位置で、ここで選択された名前・引数形を core operation に解決する。どちらの経路でも、解決後の applicability や権限の失敗により別の callable へ読み替えない。`ref_from_ptr` の core mode はその引数位置の `read` 又は `write`。失敗した write を read に弱めて受理しない。この判断による名前の全域予約は行わない。

whole pattern は RHS の型を独立に解決してから選ぶ。RHS が実 core 型の `OneBacking` なら既存の core whole pattern を使い、他の RHS の型は §16.1 と ordinary 型名の照合に従う。同じ綴りの lexical 型や同じラベルの積は core 型と区別する。RHS の評価は一度であり、core 型の一致も、個々の grant に対する元の権限の証明を置き換えない。

この経路の貸出は §13.8 の exactly-once lexical body を使う。初期化の root を支配する Domain は、その場所の既存の普通の read loan から受け取る。既存の live typed root を `ref_from_ptr(read,p,stable)` 又は `ref_from_ptr(write,p,stable)` で借りるには、§10.1 の actual ptr provenance、current incarnation、同じ実 Domain の stability、scope、表現、範囲、各 mode の access を確認する。write 用 ptr 再貸出の結果は ordinary `ref<write,T>` であり、排他的終了の権限を持たない。正当な checked write loan での root の置換には §17.4 の `replace` を使い、実旧値の返却、root incarnation の保存、更新に依存する current facts と貸出の検査を行う。通常の合法な同じ値の Copy 別束縛でも、root と Domain の対応を失わない。

この経路で開始された live typed root 全体を指す scoped ordinary ref `r` に、適用可能な read access があり、かつ `T` が Copy のとき、その current package を `read(r)` で普通に Copy できる。依存関係をコピーに保ち、変更や lifetime transition は生じない。他の place や投影の read は、それぞれの既存の source 適格性に従う。

EndRoot には `loan_exclusive_read(life) { |ending| … }` が与える同一 Domain の排他的 read loan を使う。終了を妨げる live ref や surviving dependency があれば拒否する。`destroy` へ既存の排他的 ref を渡す場合は §12.1 の操作内 reborrow とし、外側の束縛そのものを消費しない。§14.3 の Discardable 判定と、旧値を実際に読み出す `take` との適用条件の違いを保つ。Domain の値の移送とその Domain の終了は §14.5–6 の別の操作である。

### 一つの ordinary 経路の例

次の例は、型の配置を確定できる対象での source 契約を示す。shape やリテラルは適格性条件に用いない。

```newlang
struct Counter { amount: u8 }

fn main() -> unit {
    match try_allocate_one<Counter>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<Counter>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, Counter { amount: u8(1) }, stable)
            };
            let q = p;
            let old = loan_read(life) { |stable|
                let actual = ref_from_ptr(write, q, stable);
                replace(actual, Counter { amount: u8(2) })
            };
            let observed = loan_read(life) { |stable|
                let actual = ref_from_ptr(read, q, stable);
                read(actual)
            };
            let empty_again = loan_exclusive_read(life) { |ending|
                destroy(q, ending)
            };
            let full_raw = erase_slot<Counter>(empty_again);
            finalize_domain(life);
            deallocate(allocation, full_raw);
            unit
        },
    }
}
```

この例では初期化時の ordinary loan の終了後に同じ root の ptr を受け取る。write ref は置換の後にその scope を終え、次の read は実際に更新された `Counter` を `observed` にコピーする。EndRoot 以後も `p` や `q` の値が残り得るが、前の root を再貸出する根拠にはならない。あらためて別の root を同じ場所に開始してもその ptr の target incarnation は変わらない。

## 3.2b pointer で結ぶ複数の typed root

§3.2a の適格な固定配置の型には、§16.3 で選ぶ Copy／Discardable な自己 pointer 型も含む。複数の確保を組み合わせるときは、成功した各 grant から独立に空 slot と実 root を作り、各 backing に属する元の Allocation と、各 root を支配する実 Domain を追う。数・構文上の入れ子・型名・リンクの名前・更新順はその対応を証明する条件にはならない。確保に失敗した辺には新しい grant が生じず、それまでに取得した実責務が残る。明示的に受け手へ引き渡す場合を除き、その辺の処理で残った各責務を一度ずつ解消する。

ポインタを保持する固定フィールドは §17.1 の actual fixed child を使う。リンクを更新するときは、その field の実 current package の Change と、該当する conditional payload occurrence の Reset を追い、別の固定フィールドの incarnation と、重ならない兄弟の現在の事実を保つ。親に依存する集約全体の事実は必要に応じて見直す。whole replace の結果は実際に取り除いた値であり、型や予想したリンクから補ってはならない。既に選択された direct helper の場合にも、呼出し元の実 ref、ProjectionId、現在値と実効果を照合する。

実際に読み出した current `Option<ptr<T>>` は値と provenance を保持する。Copy した Option がフィールドの元の payload occurrence やその貸出を存続させることはない。読み出し結果を match で分け、その実 ptr の target が終了しておらず、現在の incarnation に対して実際に同じ Domain と access があることを §10.1 で証明できれば、他の独立 root を再貸出できる。導出には実際の ptr の出所・current incarnation と各到達辺の証拠を用いる。あるリンクが指すというだけで、その root の membership や所有・解放権限は得られない。

利用者は link の配置、更新順、切り離す時点と終端順を選べる。EndRoot では実 ptr と current incarnation、支配する実 Domain の排他貸出、当該操作の access と依存の条件を照合する。そこで得る空 slot は元の placement の範囲に対応する。後で backing を解放するときは、別に保持した実 Allocation と、空 slot から回収した同じ元の全範囲の raw Storage を照合する。Copy の locator が残る場合も、終了後の root を再貸出したり、終了した root の payload または無効な物理表現を評価したりする根拠にはならない。別のまだ生きている nonmember を選んだ場合の membership は、利用者のデータ構造の規約である。

### 採用済みの経路との対応

従来の五つの実確保と三つの固定リンクを用いた source は、上記の同じ条件の下で引き続き選択する。旧例にある位置・ラベル・回数は、各 witness が観測するプログラムの事実として扱う。

| 採用済み source | 一般則で照合する事実 |
| --- | --- |
| [五つの元と六回の設定 #235](https://github.com/wakairo/NewLang_Compiler/pull/235) | 実際の各成功に対応する別の元と各フィールドの Change、失敗した辺での先行責務の解消。 |
| [全 root が生きた状態での C の unlink #1385](https://github.com/wakairo/NewLang_Compiler/pull/1385) | C の三つの更新は各 actual field と旧値に対応する。分離しても C の root と元の権限はそのまま caller に残る。 |
| [C を先に終了し A.prev から B を借りる #1394](https://github.com/wakairo/NewLang_Compiler/pull/1394) | C の元の占有と責務の終了後に、新たな実 A.prev の読取りから B を識別し、B 自身の証明で再貸出する。 |
| [C を維持したまま B を借りる #1847](https://github.com/wakairo/NewLang_Compiler/pull/1847) | C の権限は終了や受け渡しのないまま残る。A.prev の actual value と実 Domain の照合により B を読む。 |
| [同じ writer への二つの呼出し #1865](https://github.com/wakairo/NewLang_Compiler/pull/1865) | それぞれの actual ref と old result を call ごとに証明する。二回目の実旧値と、変更されない兄弟の状態を保存する。 |

元の source 本文・固定期待値は [採用済み版の §3.2b.1–9](https://github.com/wakairo/NewLang_Compiler/blob/spec-v0-draft17.50/docs/reference/NewLang_v0_spec.md#L718-L1525) を参照する。新しい宣言や所有権移転の位置は §§16.3、17.1、18.1a–e の条件に従う。任意の graph membership や別 root の所有権の解析、並行公開、再入時の中間状態の公開は Deferred。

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

公開の `Storage` split / merge は **Deferred** とする。
同一の raw claim の中で byte を選ぶ操作は、§24 の claim-relative offset を用いる。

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

`into_slot<T>` は claim 全体を変換する。larger raw range から末尾の責務を暗黙に切り離したり、部分範囲の slot を作ったりしない。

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

動的な metadata が保持する情報と occupancy responsibility の関係は §15 に従う。

### lifetime root

**lifetime root** は、enclosing live objectのlifetimeを壊さずに
自身のlifetimeを独立に終了できるobject incarnationである。

典型例:

- lexical local のcomplete object
- 独立した BackingRegion の exact `slot<T>` から `initialize` で開始した complete object（§3.4、§14.1）

lifetime rootではない典型例:

- live ordinary struct のfixed field
- 完成した live `Array<T,N>` の fixed element
- enclosing rootの一部としてlifetimeを持つfixed subobject

同一 backing 内の動的な subrange から独立 slot を取得する公開操作は §15 の **Deferred** とする。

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
| `addr` | yes | yes |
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
```

- `iN`: two's complement signed integer
- `uN`: fixed-width non-negative scalar integer
- `mN`: true modulo `2^N` integer
- `usize`: target-sized non-negative **quantity scalar**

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

`usize` の shift は v0 では提供しない。

## 5.6 conversion と reinterpretation

### value conversion

```text
T(x)
```

は数学的な値を保つ変換であり、`x` が `T` で表現可能であることを precondition とする。

`usize` と他の数値型の間でも、変換先で表現できる場合に限り値を変換できる。
整数の値変換から ptr provenance、`Storage`、BackingRegion identity は得られない。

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

# 9. アドレス観測

## 9.1 addr

`addr` は opaque な machine address value であり、`==` と `!=` で比較できる。
この観測は §10 の `addr(p)` を含む。アドレスの等値から BackingRegion、occupancy、object incarnation、aliasing、ptr provenance は導けない。

## 9.2 uintptr = numeric address coordinate

公開 `uintptr` 型、アドレスと数値の変換、および座標算術は **Deferred** とする。

## 9.3 ordinary-safe byte-coordinate coherence

公開座標と byte offset / alignment の関係は **Deferred** とする。
範囲と alignment の検査には BackingRegion / `Storage` の範囲と §23 の target layout を用いる。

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

§3.2a の経路で実際に開始した current live root には、`ref_from_ptr(read, p, stable)` と `ref_from_ptr(write, p, stable)` の checked source を適用する。この経路での root 型の適格性は §3.2a に従う。後述する従来の §3.2 H 経路の適格性はその経路に適用する。どの場合も本節の access、provenance、currentness、同一 Domain、scope の条件を満たすことを要する。他の subobject や foreign backing の source、および `unchecked` の適用範囲は各既存規則に従う。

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

§16.3 と §17.1 の通常の source 選択は、§8.2 と本節で従来選択した H の author-qualified read の適用位置を広げない。本節の同一実 Domain と current incarnation の保証を満たす checked source は、§3.2a を含む各既選択の経路で使う。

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

`destroy`, `take`, root move-out 等、independently lifetime-ending rootを終了するoperationには別の lifetime-ending authority が必要である。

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
`take` / consume-out 後に値を別の root へ置くとき、その placement は destination 側で fresh に決まる。

同様に root governing `LifetimeDomain` relation も source root incarnation 側のstateであり、
`take` / ordinary consume-out の result `ValuePackage`へextractしない。
fresh destination root は、その lifetime-start operation が指定/管理する domain から fresh governing relation を得る。
したがって `take` した `T` を別domainで `initialize` すること自体は、`T`内部のhidden dependency/authorityがそれを別途禁止しない限り、root governing relationのtransferとはみなさない。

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
ここでの例は Domain の粒度を示す。動的な backing の subclaim や custom backing からの span の公開操作は §15・§25.10 の **Deferred** に従う。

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

### exact-layout root を使う既存の source 形式

[§3.2a](#32a-exact-layout-root-の-ordinary-source) の経路で次の形式を使う。その他の loan の適格性は既に選んだ各経路に従い、任意の place expression、一般的な入力の自動借用、範囲一般の貸出や新しい exclusive-write source form はここで選択しない。

| 認識する source | capability の条件 |
| --- | --- |
| `loan_read(place) { \|r\| … }`／`loan_write(place) { \|w\| … }` | 実際に Available で live な直接 lexical local、又は既選択の一段の固定 `@field` を、それぞれ選択済みの mode で貸す。適法な place の型に従って ref の型が決まる。Domain の ordinary read は root への stability の前提にできる。 |
| `loan_read_ptr(p) { \|r\| … }` | §13.7 の hidden stability を証明できる既存の lexical-local-derived ptr 経路。実 Domain を要する heap root は §3.2a の `ref_from_ptr` を使う。 |
| `loan_exclusive_read(life) { \|ending\| … }` | 実際の direct local Domain を §12–13 の排他条件で貸す。競合状態が live な間は生成できない。 |

表の `{ |binder| … }` は一度だけ評価する lexical block。ordinary 0..N callable の引数ではない。fresh binder の mode と有効な scope を決め、§19.1 のブロック項目と正常結果の規則を適用する。認識した貸出の不正な mode・place・body を、同綴りの ordinary call の成功へ読み替えない。貸出の body を伴わない同綴りの通常呼出しとその名前解決は §21.8 に従う。新しい全域予約語は加えない。

普通の write loan は read loan より書込 capability を要求するが、それ自体で排他性や終了の権限を得ない。同時に生きる普通の ref がある場合は実操作との競合を検査する。戻り値だけでなく body 後に残る current state の依存も、loan を閉じる前に検査する。実 loan に依存しない同じ result だけを、正常完了と貸出終了の後に渡せる。例えば provenance を保持する ptr は、終わる scope の blocking dependency が残らない場合に受け取れる。外側への Return・break・continue は §19.1 の貸出境界を越えない。

既存の貸出 capability から projection や reborrow を派生させるときは、その place に対する元の mode を強めない。実 Domain の ordinary read は root に対する stability の根拠になる。root の write access は §10.1 の ptr と backing の条件で別に証明する。別の local の貸出はその place の権限と競合から mode を決める。内側の操作で live outer binder を使うときも、実際の scope と依存関係の条件を保つ。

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
ordinary exact-layout 経路の貸出は本節冒頭と §3.2a に従う。一般の place/ptr operand、新しい loan mode と他の範囲の source は、それぞれが選択されるまで本節の適格性を広げない。

§24 の現 raw Storage と §25.9 の live 固定 Array を、各節で選んだ直接 lexical local から貸し出せる。body は一度だけ実行する。span とそこから派生する ref は実際の Array の貸出と scope に従う。
動的な claim や custom backing からの span materialization は §25.10 の **Deferred** とする。
将来この materialization を公開する場合も、同じ lexical loan-body mechanism を再利用できる。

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

型付き root は complete な値を whole slot に初期化して開始する。動的な occupancy の境界は §15 に従う。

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

§3.2a の source では `finalize_domain(life)` と書く。操作の型は:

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

metadata だけから、governing Domain の live root や依存する capability が存在しないことを仮定してはならない。

---

# 15. 動的部分初期化と occupancy responsibility

len、index、free-list 等の metadata は occupancy の状態を記述する。
metadata の値や更新だけで raw / live claim を発行、複製、破棄したり、全範囲の `Storage` を復元したりしてはならない。
同じ byte の occupancy responsibility を重複して扱ってはならない。型付き root に対する責務は §3.6 と §14 の lifetime transition で移る。

動的 subrange の claim 抽出・返却、混在領域の公開 owner・receipt、動的領域から全範囲の `Storage` を取り出す API は **Deferred** とする。
将来これらを公開する境界でも、元の BackingRegion / root に対応する責務を一度だけ移す。
claim が outstanding の間は、その責務の再発行と、責務を回収しない領域終了を禁止する。
途中状態を安全な観測や再入から隠し、失敗から戻る際は、入力の責務を返す、旧状態を復元する、または新たな妥当状態へ確定する。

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
v0 で表現する方法には whole-root lifetime-start 後の explicit fixup と logical handle / registry がある。
局所的な `unchecked` は選択済み operation の前提に §8.2 が適用できる範囲で使える。
foreign raw-location からの typed lifetime-start は §14.1・§34 の将来拡張とする。
将来safe construction mechanismを追加する場合も、fixed fieldをindependent lifetime rootとして扱う必要があるとは限らず、
construction-only stateとして独立設計する。

動的 index を用いた部分初期化や custom container の claim bridge は §15 の **Deferred** とする。`unchecked` から公開 claim を発行する経路は得られない。

## 16.3 自己 pointer を含む積と責務を運ぶ積

この節は既存の `struct Nominal { name: Type, … }` を用いる。一つの unit に有限個の適格な型と ordinary function を置ける。型名や宣言・関数のテキスト上の順序を適格性に使わない。型の構成が成立したことは、その値が参照する root の生存や Allocation／Domain の対応を証明しない。

### 16.3.1 header creation

unit の nominal header は一意の宣言 identity を登録する。登録と全型の完結を検査してから署名と関数本体を検査する。前方宣言 source を要求しない。重複した名前や解決できない型を受理しない。

### 16.3.2 incomplete headerで許可すること

自分自身を参照する `ptr<Node>` 又は concrete `Option<ptr<Node>>` の固定フィールドに限り、その積の未完結な自己 header を型解決に使える。型の表現を解決するための header は実際の値、ptr や authority を発行しない。他の型を含む相互 pointer cycle の source は Deferred。

### 16.3.3 exact Option link instantiation

自己 header の例外で使う `Option<ptr<Node>>` は §26 の既存の concrete nominal Option と同じ construct／match／Copy 規則を用いる。この例外を、未完結な型を要する他の type application や任意の generic declaration の根拠にしない。自己 pointer フィールドのほかには、既に source で表現できる完成した Copy／Discardable な storable 型を使える。全フィールドが真にこれらの特性を持つことを確かめる。nullable link の None は実 pointer を発行しない。

### 16.3.4 value-containment cycle validation

実 fixed-field と sum payload による値の内包 edge を辿って by-value cycle を検出する。ptr target はその内包 edge には入らない。実サイズ又は ABI に頼って cycle を判定しない。未使用の定義も検査する。

### 16.3.5 exact completion

各 actual 型と有限な field 集合を一度だけ完結し、型と field declaration index に結び付く distinct な fixed projection identity を得る。保証される Copy／Discardable を §4 に従って導出し、target 上の exact layout を §23 に従って確認する。重複フィールド、不完全型・不整合又は resource failure があれば、unit の登録を取り消す。

### 16.3.6 whole-unit collection / source order

同一 unit 内では、自己 pointer のある型、既に認める Copy product、§26.1 の具体 sum、ordinary non-generic function を、それぞれの declaration と contained type の規則を満たして宣言できる。既存の H+T の宣言順・関数 interposition はこの条件に従い引き続き成立する。旧制限の関係は [H+T の採用 #751](https://github.com/wakairo/NewLang_Compiler/pull/751) を参照する。この選択が §16.4 の field type／concrete family の選択を拡張することはない。

### 16.3.7 実責務を運ぶ monomorphic product

既に正当に得た concrete `Allocation`、`Storage`、`LifetimeDomain` と、既に source で適格な完成した storable Copy 型を field に持つ nonrecursive named product を宣言できる。実際の初期化子を一回ずつ通常の value-use で用い、全ラベルを一回ずつ指定して §16.2 の完成した全体を作る。constructor で元の Allocation と ptr が同じ root の責務であると推定せず、その関係が必要な操作で、実現した世界の事実を §18.1a に従って証明する。

§16.1 の whole named-field destructuring、普通の fresh binding、ordinary non-generic direct function の by-value 引数・結果、§26.1 の既に選択した concrete sum の payload として用いる。実際の field の権限・依存・provenance を保存する。§16.4 の Copy product とはその型条件で区別し、非 Copy field の部分移動や implicit cleanup は行わない。§3.2a は Discardable を要するため、この経路で非 Discardable な carrier の heap lifetime を新たに開始できることは意味しない。core `OneBacking` と legacy `LiveTail` の source issuer は各既存規則に従う。

### 16.3.8 H と普通の Copy 積の混在

同じ unit の recursive product・Copy product・ordinary function の混在は §16.3.6 に従う。以前に選んだ H+T の source も引き続き適格であり、二つの実 original の型・field・場所を別々に解決する。H と T の綴りや declaration order はその証明にならない。

## 16.4 Draft17.47 — ordinary by-value Copy nominal products

**Status and precedence.** This subsection takes effect after independent review and protected-main selection of Draft17.47. It provides the ordinary product source category defined below. Where this category applies, it replaces the ordinary-only one-leading-declaration/two-`u8` limits of §17.1 and the use-context limits of §§21.4a–b for the specified positions. The earlier forms remain valid under their applicable rules. §16.3 governs the selected recursive products and the explicit authority-bearing products as separate source categories. Mixing these categories in a unit retains each category's member, property and effect rules. A failed ordinary eligibility check cannot reinterpret a source as an alternative privileged operation.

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

完成した fixed aggregate の field identity は、解決した名義型と field declaration index に結び付く。別名、物理 offset や field 名の一致で sibling の identity を同一視しない。actual parent、current incarnation、live child、access と surviving dependency を特定して射影する。

| Source | 条件と結果 |
| --- | --- |
| `local@label` | live な direct lexical local 又は by-value formal から、actual fixed child の Copy current package を得る。親の available な値と依存を維持する。 |
| `loan_read(local@label) { \|r\| … }`／`loan_write(local@label) { \|w\| … }` | §13.8 の適格な lexical place について、使う mode に必要な actual access がある場合に、その fixed child の scoped ordinary ref を得る。 |
| `r@label` | scoped ordinary ref の binding 又は formal `r` から、実際の fixed child に同じ mode の ordinary ref を導出する。parent loan、governing lifetime と actual field の依存を保持する。 |
| `read(actual_child_ref)`／`replace(actual_child_ref, value)` | 実際に得た ref を使い、§17.4 と下記の Copy 値の規則を適用する。direct の `r@label` を実参照の引数に書ける。 |

この節の source は上記 §16.3／§16.4 の完成した型のうち、current な Copy fixed child に適用する。ordinary read は実 read access、ordinary replace は実 write capability と、その旧値を安全に返すための read access を要する。actual child を値で読むときは copy の関係を保つ。通常の ref の mode は、親の mode や実裏付けより強くならない。ordinary write の独立適格性は §11 と §13.8 に従う。core `read`／`replace` に見える綴りは §3.2a の lexical-first の解決に従い、失敗した primitive を別の候補に読み替えない。

`replace` は actual 旧値を返し、固定フィールドと enclosing root の incarnation を保つ。Change の対象は選んだ child と必要な祖先の current fact。sum field の全体を置換した場合には §26.7 に従い旧 occurrence を終了して該当する新しい occurrence を開始する。既に別であると証明した sibling の値と occurrence は保つ。効果を受ける place への依存を持つ capability が live な場合は、通常の競合条件で拒否する。caller-visible ref を受け取る known direct helper でも actual projection・mode・caller scope と effect を各 call で照合する。

一段の `@` は actual lexical place 又は actual scoped ref を基点とする。 `ptr<T>@label` の暗黙 dereference、`r.label`、chained projection、ref の escape、read から write への格上げ、partial move、field 自身の独立 EndRoot はこの source 形式で選ばない。旧 Pair、H の link、H+T の u8 の各経路もこの許可の中で引き続き使える。 [旧選択と witness](https://github.com/wakairo/NewLang_Compiler/blob/spec-v0-draft17.50/docs/reference/NewLang_v0_spec.md#L5468-L5956)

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
動的な occupancy については §15 を参照する。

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
- typed move 後に必要な self/interior/link/registry state を明示的に修正する
- address handle を公開する場合は、寿命終了による失効を API contract に明記する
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

§26.1 で選ぶ concrete closed sum は同節に従い、この ordinary function の by-value parameter と result に使える。既存の評価順、formal、通常の scope と退出の規則を適用する。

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

## 18.1a fixed field と実 root の ordinary direct call

ordinary non-generic known direct function は、選択済み lexical loan 又は §§3.2a、10.1 の checked reloan で得た root の実 ordinary ref、§17.1 の fixed child の実 ordinary ref、§16.3.7 の 実 whole product、§26.1 の選択済み具体 sum を受け取れる。§18.1c の明示保管先の更新には、同節が選択する concrete sum 全体への write ref formal も使える。scope、access、mode、実 projection とその後の caller-visible state は、関数の型の綴りより先に実 operation の条件で判断する。宣言の検査が、特定の一つの成功 caller を前提にしてはならない。

definition-time には、actual の対応を仮定しない独立した symbolic formal と、実際に使う operation の有限な相対条件で本体を検査する。fixed field の read／replace と結果の受け渡し、元の ptr／Allocation／Domain を使用する明示終了・解放の範囲で、currentness、実 Domain と backing、loan、全占有範囲と正常出口の条件を記録できる。EndRoot と backing の解放は別の操作である。実 grant が既にある場合に限る end-and-release の caller では、少なくとも以下を全て検査する。

- 実 ptr の provenance、範囲、対象の current live incarnation。
- 元の Allocation がその BackingRegion に属し、元の Domain がその incarnation の実 governing Domain であること。
- unique な typed occupancy と競合する raw claim／loan の不在。EndRoot 後に元の全範囲が回収できること。
- 各実引数の availability、必要な access、実際の effect と依存。scope の終了や明示した EndRoot に抵触する能力を残さないこと。

全ての actual call で、この条件と各出入口の post-state に出る元の対応を §§13.5a–c、18.2–8 に従って実引数へ代入し証明する。数値が等しいこと、同じ型、同じ struct の field にあること、別辺の事実、`Unknown` は必要な証明の代わりにならない。独立定義の検査又は実呼出しで証明しきれない操作は拒否する。source に一般的な `requires`、実 storage の発行を仮定する署名、間接／再帰呼出しを導入するものではない。

旧二-root terminal helper の全部を終了して解放する経路は、実 ptr・Allocation・Domain を別々に受け取って上記を証明する互換経路として使える。head の独立した責務は caller が保持する。 [元の terminal 裁定](https://github.com/wakairo/NewLang_Compiler/pull/195)

## 18.1b live root と別に配置される値の移転

§16.3.7 の完成した carrier は値に属する非 Copy の責務だけを whole move し、そこから ptr が指す別の実 root の場所や生存期間はそのまま保持する。known direct call は fixed field の実旧値やその更新と、carrier の実結果を §§18.1a、18.5–8 に沿って別々に照合する。リンクを書き換えた事実から ownership を得ることはできない。元の live root・Allocation・Domain を運ぶときは、それらが呼出し前から実在し、発行した元が一致している。head 側の ref を借りる操作の結果に、終了する head の loan を暗黙に含めない。

### 18.1b.1 legacy LiveTail source の適用範囲

次の compiler-known な名義型は元の閉じた producer／consumer に対する互換経路である。

```text
LiveTail {
    owned_ptr: ptr<H>,
    owned_allocation: Allocation,
    owned_domain: LifetimeDomain,
}
```

旧二-root producer は、distinct で live な head の実 field が current `Some(p)` を保持し、実 `p,A,D` が別の live tail の同じ元に対応すると定義時に条件付ける。各実 caller で、actual head ref の write 条件、実 current Some の値と tail の provenance、同じ元の対応を確認する。producer の実 `replace(head_link,None)` は head のリンクだけを Change／Reset する。その後の `LiveTail` 構築では三 field を全て指定して元の tail の権限を一度移し、tail は live のまま、結果は head の loan を終了しても使える。constructor はこの既存 producer でのみ使い、受け手の whole destructuring は既存の source 適格性と §§18.1c–e に従う。この型の source declaration、第三者による発行、別の shape からの権限回復は認めない。 [元の LiveTail 裁定](https://github.com/wakairo/NewLang_Compiler/pull/207)

## 18.1c 明示した保管先への引き渡し

通常の経路は、completion した carrier と §26.1 の利用者定義 closed sum、又は既にその carrier に対して使える具体 sum を使う。実際に得た available な全体を新しい variant に移し、保管先を貸して `replace` する。受け取るべき結果は、実際に取り除かれた旧 sum である。失敗側と通常出口の全責務を明示し、旧 sum が non-Discardable なら全体を受け取り、exhaustive match で実 payload を処理するか whole value のまま返す。保管先では Place と sum root を保つが、旧 Active occurrence は同じ variant の書込みでも終了する。旧 occurrence に依存する参照、終了する callee loan、又は Unknown な別名状態から実結果の権限を得ることはできない。

この一つの保管先を更新して旧値を返す ordinary non-generic known direct helper には、その保管先の具体型 `Holding` と同じ型の `ref<write,Holding>` formal を使える。実 caller は §26.1／§13.8 で ordinary local の whole sum を実際に貸し出し、書込みと実旧値の返却に必要な access と scope・alias 条件を証明する。独立の本体検査で、実 owner の移転、当該 place の一回の whole replace、実 displaced value の nonescaping return を対応づける。実旧値を返すこの役割には、それ以外の place の変更、確保や解放、保管先 ref の逃避を含めない。この formal の選択を別の参照型又は任意の ref signature へ広げない。

例えば、実 ptr と元の権限を field に持つ通常の `Owner` を構成できるとき、保管を任された関数は `replace` の実旧値を caller へ返せる。

```newlang
struct Node { next: Option<ptr<Node>>, previous: Option<ptr<Node>>, key: u8 }
struct Owner { original: ptr<Node>, capacity: Allocation, life: LifetimeDomain }
sum Holding { Empty, Held(Owner), }

fn deposit(sink: ref<write,Holding>, owner: Owner) -> Holding {
    replace(sink, Holding::Held(owner))
}
```

実 call では `sink` の current placement と必要な access、旧値の取出しとの競合、`owner` の availability と結果に残る依存を照合する。元の実 root を保持したまま保管する場合は、実 owner の各元の相関を維持する。caller は返された実 `Holding` を通常の exhaustive match で処理する。 `Empty` を受け取っても、sum の static non-Discardable が変わることはない。保管した実 `Held` を後で取り出した場合、terminal の成立は actual root と元の権限を §18.1a で再び照合する。これは source 契約であり、compiler conformance は別に確認する。

### 18.1c.1 legacy LiveTail custody の適用範囲

旧二-root 経路の `Option<LiveTail>` の local custody と、既存の `recipient_adopt`、その後の取出しと terminal を引き続き選択する。実 caller が custody の現在の None、スコープ内の ordinary write と実元の package を証明する。adopter の効果は当該 place に対する一回の whole replace であり、allocate、release、貸出の escape や他の place への Change は含まない。accept/refuse を選ぶのは消費の前である。後の取出しは actual displaced value を exhaustive match し、成功で受け取った同じ元を terminal で扱う。 [元の custody 裁定と source](https://github.com/wakairo/NewLang_Compiler/pull/215) · [固定版の詳細](https://github.com/wakairo/NewLang_Compiler/blob/spec-v0-draft17.50/docs/reference/NewLang_v0_spec.md#181c-draft-1729--bounded-two-h-live-tail-noncopy-custody-after-recipient-return)

### 18.1c.2 legacy の二箇所の known-None 消費

旧経路では二箇所だけ、実値が None であることを選択済みの source 条件で証明した consuming match で Some arm を省略できる。第一の位置は、recipient の一回の replace で退いた実旧値であり、actual caller で `Current(Referent(sink)) == None` を証明し、実置換までその fact を保持する。第二の位置は、caller の当該 local custody を実際に None に置換して取出し、貸出を閉じた後のその local であり、途中で fact を失効させる効果が無いことを証明する。その箇所で whole None value を明示的に消費する。型の non-Discardable は変わらない。この二箇所以外の match は §26.11 に従う。

## 18.1d 既存の non-Copy package の全体移転

この節は、§3.2 と §§18.1a–c の既存の source 経路が与える、完結した non-Copy package の受取り・移転・使用を定める。本節と §18.1e が明示する位置では、移転・relay・IF／Return の適格性を本節と §18.1e で判断する。§3.2 と §§18.1b–c の closed な source 記述にある該当位置の制限に優先する。この適用範囲の外では各節の source 制限を適用する。既存の source 経路も引き続き選択される。

対象は、その元の Allocation に対応する全範囲の raw Storage を型付き初期化前に保持する package と、既存の producer が返した、live typed root の元の ptr・Allocation・Domain の関係を保持する package である。後者を caller がその次の binding や relay に移すには、元の head 側の貸出が閉じ、caller が実結果を受け取っていることを要する。移転の入口は、既存の発行経路から実際に得た全体が Available であることと、置き場所の終了・開始と退出の証明が成立すること。型の綴り、フィールド数、アドレスの一致、移転回数はその証明にならない。allocation、root の開始、custody、terminal の各操作には、それぞれの既存の適用条件を用いる。

既存 producer の正当な本体は、同じ実引数から同じ全体を構築し、tail expression 又は明示した Return で結果にできる。その全体を fresh local に移してから結果にすることもできる。この処理は producer の実行中に行う。caller 側の後続移転に必要な head 側の貸出終了を、producer 内部の戻り方の前提にはしない。どの場合も元の Change と Reset の効果、退出時の成立条件が同じである。

ordinary binding への移転と、独立に検査した ordinary non-generic な direct relay を、有限で循環のない値の流れで合成できる。relay は解決済みの同じ具体型の実引数を値で一つ受け取り、実際の formal の全体を tail expression 又は Return で結果にする。途中で全体を ordinary local に移してよい。relay 内の効果はその全体の移転に限る。定義では symbolic formal を用い、型から発行済みの権限を仮定しない。各実 call では定義の証明を actual、formal、結果、caller に対応させ、同じ元の package の移転を確認する。引数の評価順序、普通の同一型の照合、明示的な whole destructuring と後続操作の適用条件に従う。実引数が既に Consumed、別の package、又は確定していない対応であるときは、その実引数に対する義務を満たさない。

各値使用は §§4.7、13.5a–c、14.5、16.1、18.2–8 に従う。source の binding を消費し、移転元の value-place の生存を終了して、移転先に新しい placement を開始する。値に属する Allocation、Storage、Domain、ptr provenance と依存関係は一緒に移る。値が指す別個の backing や root の生存・governing Domain はその操作では変わらない。移転元の place 自身を指す ptr は付け替わらない。終了する place、Domain 値の移転又は lexical scope と競合する live loan や、終了する scope に依存する結果は拒否する。普通の exclusive reborrow と lifetime-preserving replace はそれぞれの既存規則に従う。

既存の retained terminal 経路の Copy-policy MATCH では、すべての正常辺で同じ available package を保持して合流後に全体を消費する構成と、各正常辺が同じ incoming package を全体で消費して元の責務を既存 terminal で一度解消する unit の構成が使える。後者では実行される辺だけが実際に消費する。双方とも正常辺の可用性は一致し、別個の元の head の責務は残る。Copy-policy の payload を owner の証明に使うことはできない。§18.1c の custody 経路は replace が実際に返した旧値、元の相関、consume 前の拒否と cleanup の条件に従う。

§16.3.7 の実 carrier にも、ordinary binding への whole move と同じ具体型を運ぶ transparent direct relay の規則を適用する。後続の実権限確認、非透明 helper の実効果、別元の選択は §§18.1a–c と §18.1e の成立条件に従う。

## 18.1e non-Copy の IF 結果と Return

§18.1d の同じ live root を指す完結した package を各正常辺から全体で返す ordinary IF と、実際に成功した互いに素な全範囲の pre-slot grant のうち一つを選ぶ ordinary IF に適用する。§3.2 の既存の二箇所の allocation では、先に得た full raw grant を、slot や typed root を開始せずに、後続の allocation と選択を通じて全体で保持できる。後続の allocation が失敗した辺では、同じ先行 grant を pre-slot で明示的に解放できる。

raw grant の選択は lexical IF 内、又は同じ具体型の実 grant を値で受け取る independently checked な ordinary non-generic direct helper 内で行える。helper の他の入力は選択に使う eligible Copy 値であり、caller に見えるすべての効果は、選んだ元の grant の移転と、選ばなかった元の grant の明示的な解放に限る。定義は symbolic packages と相対条件で検査し、実 call で actual binding、別個の backing、元の権限、各効果と実結果を対応づける。

同じ live root の IF は、元の head 側の貸出が閉じて caller が実結果を受け取った後、既存の retained terminal 経路にある lexical IF で行う。どの到達辺にもその同じ元の live root と対応する権限が必要で、元の head の責務は別に扱う。IF の実結果は既存の whole destructuring と terminal に渡す。この IF を行うための新しい helper signature は Deferred。§18.1d の一引数をそのまま運ぶ transparent relay は使用できる。

条件と実行する腕は §27.4 に従う。正常に終わる腕は実際に Available な全体を IF の新しい置き場所へ移す。§19.1 の許す `return expression;` は enclosing function の実結果に全体を移し、退出する lexical construct の正常結果・可用性・memory の合流には入らない。正常辺が一つならその辺の状態で続き、ゼロなら正常結果も継続も存在しない。Return と通常の tail completion の両方で §§18.5–8、27.9 の退出責務を確認する。貸出と nonescaping callable の Return 境界には既存の規則を適用する。

各正常辺で外側の non-Copy 束縛の可用性を一致させる。result と package の由来、依存関係、lifecycle と caller-visible memory は同じ incoming edge に対応づけ、実 call の結果と post-state に対しても同じ対応を保つ。後続操作は到達可能な全 world で、それぞれの実際の元の権限を用いて成立させる。§13.5a の合流を近似する場合、別辺の事実・同じ型・数値アドレス又は相関を失った `Unknown` から、現在の権限の証明を得ることはできない。

元の raw grant を選ぶ場合、各該当出口で実際に選んだ元の全体が続き、他の実 grant は正しい元の Allocation と全範囲の Storage を用いて明示的に解放する。pre-slot 解放は §3.2 の live BackingRegion、全範囲の一致、有効な slot・typed root・競合する claim や依存関係の不在を要する。最初の失敗で grant は生じず、後続 allocation の失敗では、それまでに成功した grant の責務が残る。既存の二箇所の allocation では 0／1／2 個の実 grant をそれぞれ一度解消する。選んだ全体を受け取った側は、既存の exact slot から初期化して終端まで責務を果たすか、上記の pre-slot 解放を行う。異なる live typed root の選択、general MATCH／loop の ownership result、新しい package の構成・issuer、consume 後の refund は Deferred。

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
ordinary exact-layout 経路の貸出の source は §13.8 に従う。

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
- backing deallocation: live root を終了し、競合する loan を閉じ、同じ origin の全範囲の raw `Storage` と `Allocation` を消費する（§3.2）。動的領域の公開 claim API は §15 の **Deferred** に従う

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

## v0 の raw byte source

§3.2a の成功時に受け取った whole raw Storage、又は同じ経路の空 slot から戻した full raw Storage を、Available で live な直接 lexical local に保持している場合、`loan_read(raw) { |s| … }` で普通の `ref<read, Storage>` を得られる。§13.8 の既存の lexical loan を使う。実際の source と destination を同じ body でそれぞれ借りて使える。同じ actual ref を両方に使うこともできる。ref が live な間にその Storage place の lifetime を終えてはならない。

位置引数の `storage_len(s)`、`storage_read_byte(s, offset)`、`storage_write_byte(s, offset, value)`、`copy_raw_bytes(dst, dst_offset, src, src_offset, count)` を公開操作とする。§3.2a と同じ lexical-first lookup を使う。ordinary binding が見つからず、選んだ名前と位置引数形が一致する場合に限り core operation に解決する。解決後の型・bounds・権限の失敗で他方の解釈へ戻らない。新しい予約語、名前付き引数、raw 専用の貸出構文は加えない。

`storage_len` は live な現 claim の長さを観測する total operation であり、backing byte の read/write permission は不要。byte read/write/copy は call entry の実 claim、実 backing の対応する access と選んだ範囲を、scalar read ではさらに Defined を確認する。Storage place の read mode と backing の raw write permission は別に検査する。一般の raw Storage formal／call、関数引数による新しい貸出、raw 操作用の新しい `unchecked` source はここでは選ばない。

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

raw Storage claim の byte length を得る total observation を持つ。

signature:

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

公開 `storage_addr` は **Deferred** とする。raw byte 操作は現在の claim に対する長さ・offset と backing の access property を用いる。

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
falseなDefined assumptionはprecondition violationである。 v0 のここで選ぶ ordinary source は checked であり、この意味条件から raw 操作への author-qualified 構文は得られない。

read は raw representation を変更せず、Storage 値を消費または置換しない。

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

write は Storage 値を消費または置換せず、claim の identity、範囲、BackingRegion との関係を変更しない。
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

v0 は一つの overlap-safe raw byte copy を持つ。

signature:

```text
copy_raw_bytes(
    dst: ref<read, Storage>,
    dst_offset: usize,
    src: ref<read, Storage>,
    src_offset: usize,
    count: usize,
) -> unit
```

呼出しの引数順は上記のとおりとする。source と destination の authority／範囲の条件はそれぞれを実際に調べる。count がゼロの場合も live claim、両側の access と境界条件を確認する。

### authority

`Storage` はaffine raw occupancy claimであり、non-Copy / non-Discardableのままである。

`copy_raw_bytes` は Storage 値を消費または置換しない。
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

```newlang
loan_read(storage) { |s|
    copy_raw_bytes(s, dst_offset, s, src_offset, count);
    unit
}
```

これは同一Storage内のoverlap-safe `memmove`相当operationであり、
overlapする二つのaffine Storage claimを作らない。

別々の live BackingRegion に属する raw `Storage` claim は source / destination に渡せる。
v0 で同じ BackingRegion 内をコピーするときは、一つの current claim の中で source / destination の offset を選ぶ。
同じ BackingRegion に属する別々の live claim の公開は §3.3 の **Deferred** とする。将来その分割を公開する場合も、それらの範囲は互いに disjoint でなければならない。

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

動的な値を使う ordinary call も §8 の checked 条件に従う。本節は raw copy の `unchecked` source を追加しない。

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

この source 選択は raw local の write loan や `Storage` 全体の `replace` を追加しない。別途選ばれた source で置換に到達する場合にもこの規則を適用する。今回の範囲で source にない置換後の負例は checker／validator の境界で照合する。

一方、Storage 値の移送等が referent の lifetime 終了を伴う場合は、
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

**Deferred**。§24.3 の typed `take` と `initialize` の両方の前提を満たす場合は、その二つの操作で live な `T` を移送できる。
元の lifetime を終了するための権限と read access、および別の空き slot に対する initialize の権限を個別に確認する。以前の位置を指す ptr は移送先へ付け替わらない。

## 24.5 dynamic occupancy / raw subrange

動的領域からの raw subrange claim の公開は §15 の **Deferred** とする。
既に持つ raw claim での byte read / write / copy は §24.1b–24.2 の offset に従う。

---

# 25. arrays / span

固定 Array の source は §25.2a–b と §25.9 に従う。その他の概念操作の公開範囲は各節に定める。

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

具体 source は §25.2b の既選択の element read と、§25.9 の span 経由に従う。standalone の `array_element`、`array_element_ptr`、添字構文、ptr の decay はこの概念 operation から公開されない。

## 25.2a whole-value Array consuming decomposition

既に source で利用できる complete な `Array<T,N>` の実値に、`consume_array(array, { |item: T| … })` を適用できる。T と N は第1引数の解決済み型から決まる。consumer は第2引数の inline nonescaping callable block とし、binder の明示型を実 element type と一致させ、各正常完了は `unit` を返す。§19.2–4 の規則を使う。この専用位置で inline block を選び、一般の callable 型、呼出可能値を取る新しい source、明示型引数つきの generic function 呼出し、Array の構築・受渡し形式は追加しない。lookup は §24 冒頭と同じ lexical-first とする。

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
§19.4 の invocation-local な正常完了は、その一回の呼出しだけを閉じる。実 package と依存の検査を済ませ、残る index の処理に進む。
concrete `N == 1` 等を理由にouter captured non-Copy bindingを恒久consumeできる
special cardinality ruleは追加しない。

v0ではrecoverable mid-decomposition failure protocolを導入しない。
`consumer: block(T)->unit` のnormal completion structureを用いる。

## 25.2b 採用済みの固定 Array 構築と Copy read

この節は既に採用された core の `Array<Option<u8>,4>` の普通の source を維持する。適格な単位の直接 lexical original を一つ又は二つ、`Array<Option<u8>,4>{ … }` の四つの位置引数から構築できる。各要素は直の `Option<u8>::None`。一つの構築につき高々一箇所を直の `Option<u8>::Some(u8(n))` にできる。ここで `u8(n)` は有効な明示 decimal literal。型、四つの要素の数、variant と payload を検査した上で、この bounded constructor の適格性を判定する。実 initializer を左から一度ずつ評価し、一つの最終配置とその四つの fixed child に結び付ける。既存の dispatch、source 適格性と拒否を保存する。 [正確な既選択構築と一つの Some](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec_history.md#L181-L222) · [一つの Some の追加条件](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec_history.md#L323-L353)

同じ単位における一つの実 original への一つの `loan_read(array) { |r| … }` の中で、現 child を一度 `read(array_element(r, usize(k)))` で Copy できる。解決した実 binder、明示の有効な `usize` decimal literal と `k < 4` を要する。利用位置は同じ body の exhaustive by-value match の直接の scrutinee、又は明示 discard の expression item に限る。内外の call 名をそれぞれ ordinary lookup し、どちらかに binding が見つかれば coupled core に fallback しない。候補の構文認識と、型・literal・bounds・source 適格性の検査を区別する。投影した ref の単独受取りはこの互換経路で許可しない。以前の実 root／child/current package と read の対応を維持する。 [正確な既選択 read](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec_history.md#L229-L319)

元 Array が一つで、別の二項 u8 名義積の direct local が同じ ordinary ゼロ引数 `unit` body で実初期化されている既選択例では、上の read の実 Some arm 内で実 payload `v` を使い、一つの `loan_write(dst@F) { |w| replace(w, v); unit }` ができる。両 arm は ordinary `u8` を結果とし、Some arm は inner loan を閉じた後に `v`、None arm は Change を起こさず scalar fallback を返す。match 結果は outer read loan の内側に留める。§13.8 の二つの scope exit と、実 Some／None の同じ incoming edge 上の scalar・実旧値・sibling・destination post-state の対応を維持する。旧例の細部は固定した source 条件のまま適用し、§25.9 の新しい独立した経路に old witness の要素数や literal の条件を移さない。 [正確な Some-arm 更新の既選択範囲と例](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec_history.md#L381-L450)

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

live native Array の実 ref から、全 element の span を導出できる。

signature:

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
Array から span への変換は、次に選ぶ明示的な typed operation とする。

- 既に source で利用できる、完成した live 固定 Array が Available な直接 lexical local にあるとき、§13.8 の `loan_read(array) { |r| … }` 又は実 write access のある `loan_write(array) { |r| … }` を使える。`array_span(r)` はこの binder の実 Array と同じ mode・長さ・scope・依存をもつ span を返す。この経路だけで Array 構築や貸出 place の文法は広がらない。
- 同じ loan body 内に、実 span を local に受けるか、`len(s)`、`element(s, i)`、`subspan(s, start, count)` の位置引数に渡せる。添字と部分範囲は `usize` 値と実際の bounds の証明で決める。§25.6–8 の mode と scope を保存する。長さゼロの span も元の lexical scope を越えない。
- `element` が返した実 ref から、Copy 型の current package は `read(e)` で依存とともに Copy できる。実 write mode、元の実 read/write access と §17.4 の競合条件を満たせば、`replace(e, value)` は同じ fixed child の current package を置き換え、実旧値を通常どおり返す。型と値の適格性は実 child と中身で決める。どちらの操作も独立した element lifetime を始めたり終えたりしない。
- 各 call は §24 冒頭の lexical-first lookup に従う。ユーザー関数の同じ綴りや同じ数値が、実 span 由来の mode、bounds 又は actual child の証拠になることはない。ref／span とそれに依存する値・状態は body 終了前に §13.8 の scope 検査を受ける。一般の span formal や function result の source、custom backing、暗黙の貸出や `unchecked` の新形式は追加しない。

## 25.10 dynamic container / custom backing bridge

動的な claim や custom backing からの span materialization は **Deferred** とする。
固定 Array 由来の span は §25.9 に従う。metadata だけから span の access や stability を得ることはできない（§15）。

## 25.11 scope / function boundary

span は ordinary ref と同様に scope-bound / nonescaping である。次は capability の意味条件であり、v0 で選ぶ source 位置は §25.9 に従う。

意味条件:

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

等を保持し、利用時に現に live な固定 Array の ref から §25.9 の scoped span を取得する設計を検討する。
動的な claim や custom backing からの span materialization は §25.10 の **Deferred** に従う。

persistent range tokenは実コードで繰り返し必要性が確認された場合に再検討する。

## 25.14 raw bytesとの分離

spanは **live typed objectsへのaccess capability** であり、raw occupancy claimではない。

従って:

- `Storage` の代替ではない
- uninitialized bytesをtyped spanとして安全に見る機構ではない
- §24のraw byte copy authorityを表さない

live な `byte` の span は typed access、raw byte copy は raw representation state の移送として扱う。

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

v0 のsum typeは **nominal / closed / payload-carrying value type** とする。

sum typeをC `switch`用tagged unionの特殊機構としてではなく、

> valueをvariantごとのexactly-once lexical blockへdispatchする value-producing control construct

として扱う。

## 26.1 利用者が宣言する具体的な closed sum

一つの semantic compilation unit のトップレベルに、型引数を持たない名義 sum を宣言できる。

```text
sum_declaration :=
    'sum' nominal_name '{' variant_decl (',' variant_decl)* [','] '}'

variant_decl :=
    variant_name
  | variant_name '(' payload_type ')'
```

`sum` はこの declaration の導入部で認識する。他の位置での ordinary identifier は §21.8 に従う。closing brace の後に declaration の semicolon は置かない。空の variant 集合、重複した variant label、不適格な名義宣言名、重複する型宣言は拒否する。`_` は新しい sum の variant label に使わない。他の label は ordinary binding とは別の namespace で判定する。payload を受け取る match binding は ordinary binding の名前規則に従う。

payload 型には、値として既に選択された concrete scalar、完成した referent を指す既に適格な `ptr<T>`、完成した積、既知の concrete sum、または `Allocation`、`Storage`、`LifetimeDomain` の既存の concrete authority を使える。本節で宣言する別の具体 sum も、同じ unit で完結できる payload 型として参照できる。payload は target 上で整合する layout を持つ complete storable type とする。複数の値を一つの variant に直接宣言する形式は設けず、既存の積を一つの payload として使う。型が source で表せることは構成時に実値や権限を得た証明にはならない。将来の visibility の余地は §28.6 を保ち、§16.4 の積の member 適格性や既存の専用キャリアの発行・利用制限には各節を適用する。

名前の登録と衝突は shared lexical unit の規則に従う。型の宣言 identity を集めて payload 型を解決し、値として内包する依存が有限かつ非循環であることを確認する。既に別の規則で許された ptr を通じた参照は値の内包とは区別する。payload 宣言そのものを理由に、不完全型又はこの宣言から循環参照する新しい型への ptr を適格化することはできない。§16.3 などが既に選んだ再帰の例外は、それぞれの範囲内で適用する。型が未解決、不完全又は by-value cycle に入る場合は、未使用の宣言でも拒否する。型と layout を完結させた後、署名と本体を検査する。登録・完結に失敗した unit は不完全な nominal identity、署名又は source-issued value を公開しない。異なる名義型は variant 名、payload 型、layout が同じでも別の型である。

### 通常の source で使う位置

§26.3 の qualified constructor で payloadless variant 又は実 payload を一つ持つ variant を構築し、ordinary local に受け取れる。これらの具体 sum は、§18.1 の ordinary non-generic direct function で by-value の parameter と result に使える。定義は独立に検査し、各 actual を正しい型の formal に対応づけ、通常の value-use と全退出の責務を確認する。通常の値渡しでは Copy 又は whole consume を適用する。結果は実際に返された whole value とその依存であり、callee-local scope の capability や失われた権限を持ち越せない。新しい sum の承認により別の閉じた profile にあるより広いリレー、再帰呼出しや source-issued authority の新設を許可することはない。

ordinary local の current live sum は、この節の source 経路で §13.8 の direct local `loan_read`／`loan_write` により借りられる。§26.9–16 を適用し、値による match と、明示的な current ref の borrowed match を使える。borrowed match は実 parent の現在の variant を読むアクセスと、実 occurrence に必要な mode・scope を確認する。選んだ arm と payload の関連はその実 parent に結び付き、match で別の場所を借りたり親の lifetime を延ばしたりしない。入れ子の borrowed match は §26.27 に従って実際に通過した各 occurrence への依存を保つ。Copy した sum から作る新しい place の occurrence は、その Copy 元の借用 capability と区別する。

### payload の読取り・置換と責務

この節で宣言する sum の borrowed match から得た、current な payload occurrence の ordinary ref `p` に actual read access があり、payload 型が Copy のとき、`read(p)` はその current package を依存ごと Copy する。正当な ordinary write ref と必要なアクセスが揃うとき、`replace(p, new_payload)` は実旧値を返して同じ occurrence を維持する。親 sum の実 write ref に対する `replace(parent, new_sum)` は §26.7 の whole 更新である。親 root は保つが、旧 occurrence は同じ variant への更新でも終了する。以前の payload token は新しい occurrence の証拠にならない。両方の置換とも、返された旧値を通常の Copy／Discardable と各出口の規則で処理する。

これらの core `read`／`replace` に見える call は §3.2a と同じ lexical-first の解決に従い、lexical candidate が無い場合に、ここで選択した core operation を解決する。型、mode、scope、現在性又は実権限の失敗で別の call に読み替えない。依存する payload capability が live の間、同じ occurrence を終了し得る alias 書込み・whole 更新を拒否する。借用 match の `Variant(_)` と payloadless arm 自体は payload capability を作らないため、これらの場合も他の live dependency を実際に調べて親の操作を判定する。

この節のすべての match は §26.11 の exhaustive 判定に従う。payload が non-Discardable なら `Variant(_)` による値の破棄は成立せず、受け取った実値を消費、移転又は明示して返す。payload の無い variant を構築した場合でも、sum 全体の Copy／Discardable は §26.4 の型特性である。従来の §18.1c にある二つの source-proven `None` のみの消費 match は、同節で既に選んだ位置・実 current state・call の条件でのみ成立する。

### source 契約例

この例は payload 付きの二つの variant が同じ積の型を持つ場合を示す。構築後の値渡し、payload の更新、親の同一 variant への更新を一つの source 上で区別する。

```newlang
struct Sample { count: u8 }
sum Reading { Empty, Ready(Sample), Cached(Sample), }

fn sample(n: u8) -> Reading {
    Reading::Ready(Sample { count: n })
}

fn process(value: Reading) -> u8 {
    let previous = loan_write(value) { |parent|
        match parent {
            Empty => { u8(0) },
            Ready(payload) => {
                let old = replace(payload, Sample { count: u8(3) });
                old@count
            },
            Cached(payload) => {
                let current = read(payload);
                current@count
            },
        }
    };
    let displaced = loan_write(value) { |parent|
        replace(parent, Reading::Ready(Sample { count: u8(4) }))
    };
    previous
}
```

`process(sample(u8(2)))` は初回の payload-only 更新の実旧値 `2` を返す。次の whole replacement はその時の `Ready` を返して、新しい `Ready` の occurrence を開始する。この時点で初回の payload loan は終了している。

§3.2a の経路で実際に作った Domain を持つ non-Discardable な sum も、同じ by-value の構築、call、match を使う。

```newlang
sum Ticket { Vacant, Held(LifetimeDomain), }

fn pass_ticket(ticket: Ticket) -> Ticket {
    ticket
}

fn example() -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<u8>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, u8(1), stable)
            };
            let vacant = loan_exclusive_read(life) { |ending|
                destroy(p, ending)
            };
            let full_raw = erase_slot<u8>(vacant);
            let ticket = pass_ticket(Ticket::Held(life));
            match ticket {
                Vacant => { unit },
                Held(original) => { finalize_domain(original) },
            };
            deallocate(allocation, full_raw)
        },
    }
}
```

`pass_ticket` は実 `Ticket` 全体を移転する。実結果を消費する caller は、`Held` であればその元の Domain を一度終了する。この例の `Held` で live root が無い根拠は、実際に行った EndRoot である。`Vacant` の arm は Domain を取得も終了もしない。これは source 契約であり、対象の実装と各経路の実行は別に検証する。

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

§3.2a の typed allocation は §3.2a の core nominal type を payload に持つ concrete `Option<OneBacking>` を返す。その既知の instantiation は §26.9–13 で扱う。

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
§26.1 で宣言する新しい sum の variant label には `_` を使わない。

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

利用者による generic sum declaration は Deferred。既に選択した `Option` と `Result` の型と使用位置は各適用規則に従う。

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

型付き初期化には §14 の whole slot を使う。動的な部分 occupancy の公開操作は §15 の **Deferred** に従う。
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

§24 の全 raw byte 操作と §25 の固定 Array/span・全体消費について、v0 で選ぶ source と権限の条件を各節に定める。
具体的な compiler representation は `NewLang_v0_semantic_checker_model_Draft17_1.md` を参照する。

次の機構の公開 surface は **Deferred** とする。

- raw `Storage` の split / merge（§3.3）と opaque lifetime-root relocation（§24.4–5）
- 動的な claim、owner / receipt、prefix / two-range、動的領域からの whole `Storage` recovery（§15）
- custom backing からの span materialization（§25.10）
- `storage_addr`（§24.1a）、`uintptr` の公開型・変換・座標保証（§9）

target layout の公開 query API（`Layout<T>` 等）と、将来の zero-sized storable object は v0 の公開範囲から Deferred。対象上の実 size／alignment の検査は必要である。
外部 backing からの動的 responsibility の公開 adoption も Deferred（§3.1、§15）。

## 34.1 第一束の v0 解析能力

以下の範囲は第一束の v0 実装の下限であり、既存コンパイラの到達報告や新しい表層構文の選択とは区別する。各行の普通の checked 経路では、型・元権限・scope を常に検査する。ここで要求する有限の判断には、既存の明示的な分岐で確立し、operation に届く各実行可能な辺で保持されている事実を使えることを含む。関連する値や状態が変わった場合は、その事実を再証明する。既に評価された scalar の Copy や不変束縛を通じて同じ値が流れる場合、その値の事実を保持する。参照の Copy と affine な値の移送にもそれぞれ元の参照先・権限の対応を保つ。

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足 |
| --- | --- | --- | --- | --- |
| exact-layout の公開 grant と deallocate（§3.2–3.4、§23） | 成功で同一 origin の Allocation と全 raw Storage を返し、失敗で新しい権限を返さない。異なる origin や生きた root がある backing は解放できない。 | target の exact layout、元の対、成否ごとの権限の保存と解放前の状態を確認する。 | 実際の grant から得た共通の origin を、whole-value transfer、既に選択した通常の分岐と明示終了まで追跡する。合流では到達する各辺の grant と責務の対応を保つ。 | 対応や解放条件を証明できない ordinary safe な操作は拒否する。失敗値の分岐は成功側だけで grant を使用できる根拠になる。 |
| typed lifetime、Domain、貸出と住所の観測（§9–10、§13–14） | initialize は fresh な incarnation を開始する。take/destroy は対応する root を終了し、同じ範囲の空き slot を返す。`addr(p)` の等値は権限を与えない。 | 実際の root、scope、必要な capability・target access、EndRoot と Domain の条件を確認し、貸出や依存の不正な流出を拒否する。 | 既存の字句 scope と有限の明示的な分岐で、実際の original と貸出の依存を追う。到達する各出口で、消費・移送された権限を区別する。 | ordinary safe な操作は証明できなければ拒否する。選択済みの `unchecked` が許す真の前提は §8.2 に従う。数値や住所比較による権限発行はない。 |
| raw scalar と `storage_len`（§24.0–24.1b） | 現 claim の中で、必要な backing access と範囲を満たす。scalar read は Defined byte のみ。write は選んだ byte を Defined にする。 | actual current claim、範囲、access と、読み出す byte の Defined を確認する。 | 同じ claim の長さ、定数または同値と確認した不変 offset、既存 guard、same-offset write から読みに届く Defined を扱う。claim の置換や不明な影響から古い証明を引き継がない。 | 範囲を値の guard で確かめられる場合は枝で細分できる。Defined や元の権限を guard 任せにしない。ordinary safe な読書きは証明できなければ拒否する。 |
| overlap-safe raw copy（§24.2） | 元のsnapshotをコピーし、Defined と Unspecified を保存する。同じ current claim 内では重なりを許し、別々の live BackingRegion 間でも使える。 | copy の入口では、両端の実際の claim、access、加算でwrapしない範囲を確認する。source の Defined は入口の条件に含まれない。後続のscalar readには、snapshotに従って当該byteの Defined を別に確認する。 | 定数・不変値・明示 guard が示す長さと offset を扱う。offset と長さが定数、または一意の値と証明できるときは、既知の Defined 区間をsource snapshotから移し、到達する辺すべてで保持できる分を後続読取りに使う。 | 入口条件の証明を欠く ordinary safe な copy は拒否する。入口条件が揃えば、コピー元の Defined を証明できなくても copy できる。移したbyteの状態を追えないときは、後続のordinary safeなscalar readに Defined の根拠を与えない。 |
| 固定 Array 由来の scoped span（§25.5–25.11） | live Array の ref から同じ mode と scope の span を得る。範囲内の element/subspan を選び、終端の空範囲も表せる。 | 実際の Array と scope の依存、mode、範囲、無効化や逃避を検査する。 | Array の長さと proven subspan の長さ、定数・不変値・明示 guard が与える同じ添字や範囲を扱い、字句 scope と実際の projection に結び付ける。 | 実測可能な bounds は guard で補える。証明のない ordinary safe projection は拒否する。一般の disjointness 推論はこの範囲に含めない。 |

`unchecked` は、既に当該 operation で選択された表層と §8.2 の条件に従い、真の前提の証明責務を局所的に引き受けるために用いる。明示的に引き受けた前提はコンパイラが証明した事実と区別して保持する。権限の発行、消費・解放責務の免除、scope の延長や Deferred な入口の選択には使えない。raw 操作や span にどの author-qualified 表層を選ぶかは、それぞれの source／証拠の裁定で扱う。

## 34.2 第二束の v0 解析能力

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足 |
| --- | --- | --- | --- | --- |
| 完結した non-Copy package の全体移転 | 移転元の value-place が終了し、値に属する元の責務を実際の移転先へ一度渡す。 | 値の同一性、元の権限、依存関係、可用性と置き場所の生存を確認する。 | 既存の発行経路から得た実 whole value を、有限の lexical flow と独立に検査した transparent direct relay の actual、formal、結果に対応させる。同じ Copy 値の不変な別束縛は、その同値が成立する間、選択に使う事実を保つ。 | 元の package、依存関係又は退出を証明できない操作は ordinary safe で拒否する。 |
| 既存 package の IF と Return | 実際に通る辺で一つの元を返し、走った辺で生じた他の責務を解消する。Return は function exit になる。 | normal edge の可用性、実際の元と result／post-state の相関、各正常出口の責務を確認する。 | 有限の非循環な reachable edges と実 call に対し、同じ live original を伝える経路、又は互いに素な既存 pre-slot grants を選択・明示解放する経路の相関を追う。 | 近似で相関が失われた場合は後続の権限使用を拒否する。既存の限定的な `unchecked` の適用範囲は §8.2 に従い、元の責務や issuer を作らない。 |

解析の拡張順と代表観測は [v0 完成判定の設計](../NewLang_v0_Completion_Design.md#第二束の解析拡張と観測) を参照する。

## 34.3 第三束の v0 解析能力

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足 |
| --- | --- | --- | --- | --- |
| 型を指定した exact grant と失敗 | 成功時だけ一つの元の raw grant が生じる。slot と raw の往復は同じ全範囲と責務を使う。 | source で成立する完成型と target layout、実 grant の範囲・整列、live occupancy と元の対、各正常出口の責務を確認する。 | 確定した型の layout と actual Option success binder から、有限の lexical 移送と明示分岐を通じて同じ grant を追う。複数の独立した成功を別の元として扱い、失敗辺では先に得た各 grant の状態を保持する。 | layout、元の対、状態または退出を証明できない operation は ordinary safe で拒否する。 |
| typed lifetime と lexical loan | 初期化は fresh な root を作り、貸出は同じ live root を scope と mode の範囲で借りる。終了は同じ Domain と live root に対応する。 | 同じ実 Domain と incarnation、実 access、排他・非逃避、surviving current state、依存を確認する。 | 有限の明示分岐と字句的な nested loan で実際の root・Domain・貸出の対応を追う。Copy ptr の不変な別束縛でも値の同一性を保ち、終了した元と新しい incarnation を区別する。whole root の Copy read は、実際の初期化や置換が残した current package と依存を使う。 | 以前の lifetime や同じ数値の住所から現在の stability を得ない。証明のない checked call は拒否する。既に選択された author-qualified H read の範囲は §8.2／§10.1 に従う。 |

[完成判定の設計](../NewLang_v0_Completion_Design.md#第三束の解析拡張と観測) に段階的な拡張と証拠を示す。

## 34.4 第四束の v0 解析能力

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足 |
| --- | --- | --- | --- | --- |
| concrete nominal sum の宣言と流通 | 型と variant は名義 identity で決まり、実 payload package を ordinary value-use で受け渡す。 | 型の完結、target layout、完全な variant 解決、exact 型の call／result、Copy／Discardable、各出口への責務の保存を検査する。 | 一つの unit の有限な非循環 by-value 型依存、明示した exact な nominal constructor と direct-call の actual／formal／result を追う。 | 未完成の型、layout の不確実性、証明できない元の権限・依存を持つ出力は拒否する。 |
| consuming／borrowed match と occurrence | 実 variant を一度選び、値なら全体を使い、借用なら parent と actual occurrence に依存する ref を得る。 | 網羅性、各 arm の exact 型、mode と scope、consuming discharge、current occurrence と更新の競合を確認する。 | 有限な arm／loan とその入れ子、known direct call で、実 scrutinee、parent／payload occurrence、Change／Reset と生存後の依存を追う。関連する変更で current variant の保証を失効させる。 | current occurrence の維持又は別名との非競合を証明できない場合は操作を拒否する。variant 名や同じ tag だけで元の値・権限を復元しない。 |

[完成判定の設計](../NewLang_v0_Completion_Design.md#第四束の解析拡張と観測) に必要な証拠と拡張順を示す。

## 34.5 第6ステップの v0 解析能力

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足 |
| --- | --- | --- | --- | --- |
| 再帰 pointer を持つ固定積、固定 field と Change／Reset | 間接参照の identity と値の内包を分ける。実 field の更新時に固定 incarnation を保ち、該当する conditional occurrence を更新する。 | 型完結、実 root／field、mode と依存、実 current value と効果が及ぶ場所を検査する。 | 有限な field graph、実 lexical scope、distinct sibling、明示された call／分岐の実更新を追う。Copy と不変束縛を通じ、live target と元の Domain の対応を保つ。 | 型完結、actual provenance、alias、currentness 又は有効な貸出が証明できなければ操作を拒否する。 |
| live root の責務を運ぶ carrier と解放 | 実元の責務が全体で移り、別個の実 root と占有は、EndRoot を実行するまで維持される。 | 全出口での matching release／移転、実 call と Alias／Change／Reset、non-Discardable な旧値の処理を検査する。 | 既存の実 grant と有限な whole transport／ordinary match／known direct summary を、実際の caller entry と post-state に結び付ける。別の到達辺の元を混同せず、legacy known-None の二箇所の current fact と通常の exhaustive 構成を区別する。 | 未証明の元の対応や app membership を authority にせず、通常の checked 操作は互換経路を含め個別に拒否する。 |

[完成判定の設計](../NewLang_v0_Completion_Design.md#第6ステップの解析拡張と観測) に拡張順と証拠を示す。

## 34.6 固定領域の公開操作と v0 の境界

| 裁定 | 内容 |
| --- | --- |
| v0 で選ぶ | 現 whole raw の `storage_len`、scalar byte read/write、overlap-safe copy（§24）。Array の採用済み構築・Copy read（§25.2b）、固定 Array 由来の lexical span と element／subspan（§25.9）、既に得た Array 値の `consume_array`（§25.2a）。 |
| v0 で選ぶ | Domain の構成・終了・全体移送、既存 exact-layout と `Option<OneBacking>`、既存の具体的な closed sum（§§3.2a、14.5、26.1）。 |
| Deferred | address-sensitive value の専用 in-place 終了、追加の Domain・allocator API／failure representation、他の lexical loan／一般 Array 構築・span formal・borrowed result、利用者定義 generic sum、追加の sum 使用位置。 |
| Deferred | general external/static backing、device／MMIO と public FFI、公開 trap／abort／halt、persistent function pointer。§3.1 の import obligation を保ち、shared／aliased／device view から safe BackingRegion を発行しない。§14 の foreign construction は将来の extension point。対象の検証では private な platform／unchecked hook、実験用の C compatibility frontend や生成 shim を使える。これらは公開の import／FFI source や新たな検証実行の認可を発行しない。§8 の `assert(P)` 等が所定の条件で起こす diagnostic trap と、§29 の fatal diagnostic の扱いは維持する。 |
| 実装側の後工程 | direct C aggregate ABI lowering／aggregate varargs 最適化。最初の実装は厳密な ABI の処理を generated C shim に委ねられる。 |

この裁定は §24 の call entry の範囲・effect、§25 の nonescape、通常の Copy／move と各正常出口での non-Discardable package の処理を検査対象とする。証明の下限と観測は [完成判定の設計](../NewLang_v0_Completion_Design.md#第7ステップの解析拡張と観測) に示す。現在選ばない対象の調査経緯は固定版を参照する。 [従来の未決一覧](https://github.com/wakairo/NewLang_Compiler/blob/7d5ca2525336a2b850f64c67e619073e851e7f89/docs/reference/NewLang_v0_spec.md#L9186-L9220)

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

Storage の current-value facts、raw representation state、target access property、root placement backing relation、governing Domain relation、および value-owned package の境界は §§3、13.5a、14、24 に従う。
この束に関係する旧Draftの裁定は [Draft17.49 の §34](https://github.com/wakairo/NewLang_Compiler/blob/68e541f70ba39a0ef09000a675d9b9f2f0b444ee/docs/reference/NewLang_v0_spec_Draft17_49.md#L14108) と [Design-Intent Ledger](../NewLang_Design_Intent_Ledger.md) を参照する。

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

BackingRegion / Allocation authority、backing dependency と Storage-slot roundtrip は §§3・14 の Provisional mechanism とする。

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

固定 Array 由来の scope-bound span、zero-length span、no persistent range token は §25 の Provisional mechanism とする。

実装時には特に:

- large state の destructure/reconstruct boilerplate
- loop parameter の肥大
- callable block capture restriction
- source-level `move` keyword 不在の diagnostics
- borrowed spanをreturnできないことによるAPI friction
- 固定 Array 由来の span が live な間、coarse LifetimeDomain が他の root の終了も止める頻度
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
- typed `swap` / `take + initialize` / raw byte copy の境界が library 実装で自然か
- ordinary `ref<read,Storage>`をspecial stability無しでraw-copy authorityとして使う区別がlibrary author / compiler diagnosticsに自然か
- raw backing byte mutationを`Change(StoragePlace)`としないmodelがoptimization / diagnostics双方で明瞭か
- lifetime root preconditionがcontainer/allocator実装で過度なuncheckedを要求しないか
- BackingRegion / Allocation separationがallocator / arena / containerで自然か
- root placement backing relationとvalue-owned backing stateの分離がchecker / diagnosticsで自然か
- root governing-domain relationとvalue-owned `LifetimeDomain` identityの分離がchecker / diagnosticsで自然か
- distinct live BackingRegion non-alias invariantがordinary safe codeでは十分で、OS/FFI special aliasをlocalized boundaryへ閉じ込められるか
- full-range Storage requirementがdeallocation APIを過度に煩雑にしないか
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
- immutable binding / value-flow model が real systems code で過度な boilerplate を生まないか
- loop-carried state が過度に肥大しないか
- explicit `move` keyword 不在でも diagnostics / ownership transfer が十分明瞭か
- compilation time / memory が許容範囲か
- `span<read/write,T>` がrefのrange版として理解可能か
- persistent range token無しでもreal systems APIを自然に書けるか
- borrowed span return不可がparser / range library等で過度なboilerplateを生まないか
- Array -> span / subspan / element projectionだけでfixed-array codeが自然か
- 固定 Array 由来の span を安定させる common/coarse LifetimeDomain が、他の root の終了を過度に制約しないか
- overlapping write spansを許す`write != exclusive`がsingle-thread systems codeで自然か
- zero-length spanがpointer sentinel無しで自然に実装できるか
- coarse range effect summaryが実用コードを過度にrejectしないか
- span導入がpointer arithmetic / one-past等のC semanticsをnative coreへ逆流させないか
- C migration path が現実的か

v0 で不自然さが出た設計は、互換性よりも修正を優先してよい。
