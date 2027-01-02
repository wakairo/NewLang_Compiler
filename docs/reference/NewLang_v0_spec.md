# Pank Minus 0.7 仕様書

> 正本と版の確認方法は [CURRENT_SPEC](CURRENT_SPEC.md) を参照してください。
>
> Pank Minus 0.7 は、初回のコンパイラ実装と価値検証の分母を定める版である。以下の「v0」はこの版で選んだ実装・公開範囲を指す。
> ISO 規格相当の網羅性・厳密性・用語整備を目標としない。
>
> v0 で最も重要なのは、**実装可能な意味論の核を明示し、設計上の仮定を検証可能にすること**である。
> 公開 source として選んだ構文・条件は、この版の規範である。概念記法から追加の構文は生じない。

## 0. 文書の読み方

この仕様書では、項目を次の状態で扱う。

- **Fix** は v0 で採用した規則。
- **Provisional** は v0 で採用し、将来の版で再検討し得る規則。この版では本文の条件に従う。
- **Deferred** は v0 の公開範囲から外し、将来の仕様で検討する事項。

型や操作の意味条件を示す概念記法と、本文が選んだ実 source の形を区別する。source 例は該当する規則で読む。過去の裁定・例・compiler の観測は、[変更履歴](NewLang_v0_spec_history.md) と [設計台帳](../NewLang_Design_Intent_Ledger.md) から固定版を参照する。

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
- v0 の用途を越える任意幅の整数 literal 算術
- Pin / Unpin 型system
- relocation trait / destructive-move trait
- move や replace に伴う自己 pointer・内部 pointer の自動修正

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

## 3.2a exact-layout root の ordinary source

source で表現でき、対象上で完全な storable layout と正のサイズを持つ、completed Sized かつ Discardable な型 `T` にこの経路を適用する。対象の size・alignment と値の有効な表現を確定できることを要する。型の宣言・構成は各型の規則に従う。独立した確保の数、位置、宣言名は適格性の条件に含めない。

### 確保、失敗と全体の受取り

次の実ソースは §3.2–3.4、§13–14 の状態遷移を使う。

| ソース | 実行に必要な対応と結果 |
| --- | --- |
| `try_allocate_one<T>()` | target の `sizeof(T)` と `alignof(T)` で失敗可能な確保を行い、`Option<OneBacking>` を返す。実際に成功した場合にだけ、別の live backing と重ならない fresh な BackingRegion に対する一つの `Allocation` と、同じ元の公開範囲全体の raw `Storage` を返す。この成功境界が、その論理範囲の target 上での ordinary read/write access を成立させる。allocator は解放に必要な同じ元の handle を Allocation として保持する。型情報や外部 allocator の結果を core grant の代わりに使えない。 |
| `let OneBacking { allocation, raw } = grant;` | 実際の `Some` が渡した全体を一度消費し、同じ元の `Allocation` と raw `Storage` を別々の束縛に受ける。§18.1d–e で認める再束縛、relay、IF／Return を経た同じ全体も受け取れる。 |
| `into_slot<T>(raw)`／`erase_slot<T>(empty)` | `into_slot` は §3.4 の exact range、alignment、raw occupancy を確認して空 slot を返す。`erase_slot` は実際に得た空 slot を全体で消費し、同じ範囲の raw claim を返す。 |
| `lifetime_domain()`／`finalize_domain(life)` | fresh な Domain を得る。終了時は実 Domain に属する live root や依存する live capability が無いことを確認して、その Domain を消費する。 |
| `initialize(empty, value, stable)` | 当該 `slot<T>` を消費し、実値を通常の value-use で受け取る。`stable` が貸す実 Domain の下で fresh な root を開始して `ptr<T>` を返す。§14.1 の target write access を要する。 |
| `destroy(p, ending)` | `p` が指す live root と同じ実 Domain の排他的 read capability を用いて §14.3 の EndRoot を行い、同じ置き場所の空 slot を返す。 |
| `deallocate(allocation, raw)` | 実 `Allocation` と、同じ live BackingRegion を全て覆う raw `Storage` を一度ずつ消費する。live root、空 slot、重なる claim や競合する依存が残る範囲は解放できない。 |

`None` は新しい root、BackingRegion の責務、Slot、Domain を呼出側へ渡さない。boundary の途中で取得した resources はその boundary が戻る前に回収し、すでに呼出側が持つ責務は caller に残る。通常の `try_allocate_one<T>()` の失敗は trap ではない。生じた grant は既存の §26 の exhaustive な by-value MATCH で取り扱う。実 `Some` の `OneBacking` は当該 unit 内で同じ core nominal identity を持つ、`allocation: Allocation` と `raw: Storage` の二項からなる non-Copy／non-Discardable package とする。Some の型付き成功は、まだ実 `T` が live であることを示さない。`Some(_)` で責務を破棄できない。

正確な `slot<T>` への変換は実 claim の範囲・配置で決まる。確保時に型引数を使ったことだけで別の claim や型の適合を仮定しない。公開範囲の外側の allocator private capacity、header、rounding は target 側の契約に従う。利用者は各 grant の使用・分岐、Domain の粒度、適法な解放の順を選ぶ。型付き初期化前の whole raw grant は該当権限でそのまま解放できる。型付き開始後に解放するときは、実その root を終了して同じ全範囲を回収する。ある root の終了、別個の Domain の終了及び対応する backing の解放の順は、各実際の依存で判断する。§14.2 の `take` は同じ実 root の値と空 slot を取り出す。該当する排他貸出の body で §27.1a の二結果を受け取る。この受取りは §3.2a の確保・初期化で選ぶ型を広げず、貸出外への複数結果受取りも追加しない。

### 既存の名前解決と貸出

`try_allocate_one<T>`、`into_slot<T>`、`erase_slot<T>` の明示した型引数つき形はこの経路の primitive operands を解決する。`T` の選択は ordinary 型名と既存の型適用規則に従う。普通の call に見える `lifetime_domain`、`initialize`、`destroy`、`finalize_domain`、`deallocate`、`ref_from_ptr`、`ptr_from_ref`、`read`、`replace` は同じ名前に見える lexical binding があれば §21.8 に従って解決する。それが無い位置で、ここで選択された名前・引数形を core operation に解決する。どちらの経路でも、解決後の applicability や権限の失敗により別の callable へ読み替えない。`ref_from_ptr` の core mode はその引数位置の `read` 又は `write`。失敗した write を read に弱めて受理しない。この判断による名前の全域予約は行わない。

whole pattern は RHS の型を独立に解決してから選ぶ。RHS が実 core 型の `OneBacking` なら既存の core whole pattern を使い、その形にも §16.1 の `field_binding` を当てる。他の RHS の型は §16.1 と ordinary 型名の照合に従う。同じ綴りの lexical 型や同じラベルの積は core 型と区別する。RHS の評価は一度であり、core 型の一致も、個々の grant に対する元の権限の証明を置き換えない。

この経路の貸出は §13.8 の exactly-once lexical body を使う。初期化の root を支配する Domain は、その場所の既存の普通の read loan から受け取る。既存の live typed root を `ref_from_ptr(read,p,stable)` 又は `ref_from_ptr(write,p,stable)` で借りるには、§10.1 の actual ptr provenance、current incarnation、同じ実 Domain の stability、scope、表現、範囲、各 mode の access を確認する。write 用 ptr 再貸出の結果は ordinary `ref<write,T>` であり、排他的終了の権限を持たない。正当な checked write loan での root の置換には §17.4 の `replace` を使い、実旧値の返却、root incarnation の保存、更新に依存する current facts と貸出の検査を行う。通常の合法な同じ値の Copy 別束縛でも、root と Domain の対応を失わない。

この経路で得た live typed root の scoped ordinary ref に対する `read`／`replace`／`store`／`swap` の公開適格性は §17.4 に従う。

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

任意の graph membership や別 root の所有権の推定、並行公開、再入時の中間状態の公開は Deferred。

## 3.2c 実行時の長さの配列 `HeapArray<T>`

`HeapArray<T>` は、実行時に決まる個数の `T` が連続する動的領域の、唯一の持ち主である。全要素は確保の時から解放まで live で、要素数は変わらない。non-Copy かつ non-Discardable とする。

`T` は、数値型、`bool`、`byte` と、それらだけから成る積及び固定 Array のうち、target 上の大きさが1以上の、完結した型とする。

| ソース | 条件と結果 |
| --- | --- |
| `try_heap_array<T>(n)` | `n: usize` を一度評価する。成功すれば、ちょうど `n` 個の `T` を覆う fresh な BackingRegion を標準の確保器から得て、全要素をゼロの値で初期化し、`Option<HeapArray<T>>` の `Some` で返す。 |
| `array_span(r)` | 貸した持ち主から、全要素の span を得る（§25.9）。 |
| `release_heap(b)` | `HeapArray<T>` の値を一度消費する。全要素の寿命を終え、領域を標準の確保器へ返し、`unit` を返す。 |

- **失敗。** `n * sizeof(T)` の数学上の値が target の `PTRDIFF_MAX` を超える要求は、確保を試みる前に `None` とする。この判定は桁あふれで変わらない。確保に失敗した場合も `None` とする。どちらも trap ではない。`None` は新しい責務を渡さず、呼出側が既に持つ責務を変えない。
- **長さ0。** `n` が0なら確保を行わず、BackingRegion を持たない `Some` を返す。その範囲の長さは0で、`release_heap` は同じように一度だけ行う。
- **ゼロの値。** 数値は0、`bool` は `false`、`byte` は0とし、積と固定 Array は構成要素のゼロの値から成る。
- **領域。** 領域は要素だけを覆い、管理情報を置かない。別の live な HeapArray、slot、local の範囲と重ならない。
- **長さの事実。** 同じ持ち主から得る全体の範囲の長さは、いつも確保の時の `n` に等しい。持ち主を移しても変わらない。

要素の寿命は、持ち主の値が隠して持つ governing identity に従う。この identity と、領域の Allocation 及び占有の責務は、source から個別に取り出せない。

### 移転、分解、解放

`HeapArray<T>` は普通の non-Copy 値として扱い、value-use（§4.7）、評価順（§7）、消費と移転（§18.6）、合流と退出（§§27.3–4、27.9）の規則をそのまま用いる。持ち主の移転は、領域、要素、長さ、governing identity を変えず、要素を写さない。貸出中の持ち主と、それを field に持つ積は、消費も移転もできない（§13.7）。ただし、下の「持ち主の入替え」の操作は、`w` で貸出中の place の持ち主だけを替えられる。

次の位置に使える。

- ordinary local、普通の非 generic 関数の by-value parameter と result
- §16.3.7 の積の field。field が複数あってもよい
- §26.26a の、持ち主を運ぶ `Option` と利用者の直和の payload
- `loop` の仮引数（§27.5）。`HeapArray<T>` と、§26.26a の持ち主の値である積を運べる。仮引数の束縛は、貸出しと持ち主の入替えについて ordinary local と同じに扱う

`HeapArray` を field に持つ積は non-Copy かつ non-Discardable になる（§4.5）。取り出すには §16.1 の全体分解を使い、field だけを消費することはできない。分解は領域を解放しない。得た `HeapArray` の束縛が、それぞれの解放の責務を持つ。

一つの関数の中で、取得済みの持ち主は、後の確保が `None` になった経路を含むすべての正常な出口で、解放するか、移すか、結果として返す。

### 持ち主の入替え

place にある `HeapArray<T>` の持ち主を、別の持ち主に替えることを**入替え**と呼ぶ。place は、ordinary local 又は積の field の `HeapArray` とし、実 `ref<write,HeapArray<T>>` の `w` で指す。入替えを起こす操作は次とする。

| ソース | 条件と結果 |
| --- | --- |
| `replace(w, v)` | `v` の持ち主を place に置き、place にあった持ち主を返す。`v` は貸出中であってはならない（§13.7）。返された持ち主は普通の non-Copy 値で、解放の責務を持つ。確保も解放も行わない。 |

入替えを起こしうる操作には、次を適用する。

- **借りた範囲。** place にある持ち主の領域から得た範囲、要素の ref、それらに依存する値が live な間は、操作を拒否する。live かどうかは §13.5a に従い、compiler は束縛の scope の終わりまで live と扱ってよい。別の place から得たと示せない時も拒否する。要素の型や、範囲と ref の違いは、別の place である証拠にならない。
- **失効。** 入替えの前に得た上の範囲と ref は、入替えの後に使えない。新しい領域の番地が古い領域と同じでも変わらない。place を指す ref は引き続き使え、そこから得る範囲は新しい持ち主のものになる。
- **関数を越える時。** 関数が入替えを起こしうる時は、その効果を呼出しごとに実際の place へ当てはめ、呼ぶ側と、間のすべての関数で借りた範囲を同じ条件で確かめる（§§13.5b、25.11）。仮引数どうしの重なりのように、関数の中だけでは決まらない時も、すべての呼出しで確かめる。`if` の片方だけや、くり返しの二周目以降の入替えも数える。
- **事実。** 入替えが起きた経路では、place の長さと要素の事実を失い、新しい持ち主の事実に替わる。同じ place かもしれない別の place についても、前の長さと要素の事実を使わない。呼出しごとに実際の place を当てはめる検査をこれに代える時は、すべての呼出しで行う。くり返しや合流の後は、到達しうるすべての辺で成り立つものだけが残る。入替えを起こしえない呼出しは、長さの事実を失わせない。
- **起きなかった経路。** place の持ち主、要素、長さ、解放の責務は前のままとする。新しい持ち主の確保に失敗した時は、入替えの前なので、これに当たる。
- **領域。** 入替えそのものは、要素を写すことも、新しい領域が古い領域と別の番地にあることも求めない。place に持ち主が無い時点は、ソースから見えない。

### この版で選ばないもの

`HeapArray<T>` そのものの place には、上の「持ち主の入替え」の操作だけを使える。`store` と `swap` は使えない。`HeapArray<T>` を内包する型の place に、参照越しの `replace`、`store`、`swap` は使えない。直接の貸出、`r@label`、仮引数、直和の payload など、どこから得た ref でも同じとする。内包は積、直和、固定 Array、generic の実体を通して再帰的に決める。

ほかに、伸長と再確保、初期化しない確保、ほかの確保器、`HeapArray` の直接の ref の仮引数、`HeapArray` を運ぶ `Option` と直和についての §26.26a の選ばない位置、固定 Array の要素、generic の実引数、heap root への配置は **Deferred** とする。要素の ref への `ptr_from_ref` も選ばない。

### 例

```newlang
struct Text { data: HeapArray<u8>, used: usize }

fn new_text(data: HeapArray<u8>) -> Text {
    Text { data: data, used: usize(0) }
}

fn push(t: ref<write,Text>, x: u8) -> bool {
    let out = array_span(t@data);
    let at = read(t@used);
    if (at < len(out)) {
        store(element(out, at), x);
        store(t@used, at + usize(1));
        true
    } else { false }
}

fn end_text(t: Text) -> unit {
    let Text { data, used } = t;
    release_heap(data)
}

fn main() -> unit {
    match try_heap_array<u8>(usize(4096)) {
        None => { unit },
        Some(b) => {
            let t = new_text(b);
            let ok = loan_write(t) { |w| push(w, u8(65)) };
            end_text(t)
        },
    }
}
```

`release_heap(data)` を書かなければ、`data` が Available のまま正常な出口に達するので拒否される。`used` は利用者の値で、言語はこれを要素の初期化や範囲の証拠にしない。

同じ `Text` を、中身を保って広げる。`to` と `from` の scope は、`replace` の前に終わる。

```newlang
fn grow(t: ref<write,Text>, n: usize) -> bool {
    match try_heap_array<u8>(n) {
        None => { false },
        Some(big) => {
            let fits = loan_write(big) { |w|
                let to = array_span(w);
                let from = array_span(t@data);
                if (len(from) <= len(to)) {
                    copy_elements(subspan(to, usize(0), len(from)), from);
                    true
                } else { false }
            };
            if (fits) {
                release_heap(replace(t@data, big));
                true
            } else {
                release_heap(big);
                false
            }
        },
    }
}
```

次は拒否する。`old` は `t@data` の持ち主から借りた範囲で、`replace` の時に live である。

```text
let old = array_span(t@data);
release_heap(replace(t@data, big));
len(old)
```

次の呼出しも拒否する。`a` と `b` は同じ place を指すので、`replace` の前に確かめた `b@data` の長さは使えない。

```text
fn first(a: ref<write,Text>, b: ref<write,Text>, e: HeapArray<u8>) -> u8 {
    if (usize(0) < len(array_span(b@data))) {
        release_heap(replace(a@data, e));
        read(element(array_span(b@data), usize(0)))
    } else {
        release_heap(e);
        u8(0)
    }
}

loan_write(t) { |w| first(w, w, e) }
```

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
compiler が root 条件と実権限を証明できない場合は EndRoot を拒否する。§8.2 が許す利用者による前提の引受けは、そこで選ぶ read 再貸出に限る。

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
| `HeapArray<T>` | no | no |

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

§16.3 の未完結な自己 header は値型として使えない。型の完結前の例外は同節の自己 pointer フィールドに限る。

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

利用者が指定する `noncopy`／`nondiscardable` の公開宣言構文は Deferred。以下は意味上の制約である。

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

`bool` と `byte` はこれらの数値型と別型とする。`char` は別型として区別し、値域・構築・対象 layout の公開 source は Deferred とする。

<a id="51a-byte--ordinary-raw-representation-octet-scalar"></a>

## 5.1a バイト表現を表す `byte`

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
真の値の前提は §8.4 の `assert` により利用者が引き受けられる。数値専用の `unchecked` は Deferred。

同じ `iN` 型どうし、又は同じ `uN` 型どうしの二項算術は次のとおり。下の `T` は operand の同じ厳密型を表す。

```text
T + T -> T
T - T -> T
T * T -> T
T / T -> T
T % T -> T
```

商と余りは §5.4 の前提・結果に従う。`iN`／`uN`／`usize` の単項 `-` の公開演算は Deferred。型付き負数 literal は §6、`mN` の単項 `-` は §5.3 に従う。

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

同じ `iN` 型どうし、及び同じ `uN` 型どうしにも、`==`、`!=`、`<`、`<=`、`>`、`>=` を定義する。いずれも実値を比較し `bool` を返す。大小関係はその型の符号付き又は符号なしの数学値に従う。型又は幅の異なる operand に比較のための暗黙変換は行わない。比較から得た事実の保持と失効は §34.7 に従う。

一つの式に二項演算を並べる時は、`*` `/` `%`、`+` `-`、比較、`&&`、`||` の順に先に結びつく。同じ順の算術は左から結びつく。shift は比較より先に結びつき、ほかの算術や shift と並べる時は `{ }` で分ける。比較は連ねられない。別の順にまとめる時は、項に字句 block `{ … }` を置く。結びつき方によらず、項は §7.1 の記述順で評価し、前提は途中の計算ごとに求める。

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

v0 の shift は左引数が `uN`、右引数 `n` が `usize` の `<<` と `>>` に限り、結果は同じ `uN` とする。`n < N` を確認する。`<<` は上位桁を捨て、`>>` は上位桁をゼロで埋める。右引数は shift の回数であり、被演算子の型の値へ暗黙変換しない。

signed shift は v0 では提供しない。

`usize` の shift は v0 では提供しない。

## 5.6 conversion と reinterpretation

### value conversion

```text
T(x)
```

は、§21.8 に列挙する core 整数型又は `byte` の綴り `T` と、通常の値式 `x` を一つ持つ明示的な値変換である。対象型はその core 型に確定し、同じ綴りの普通の callable を探さない。引数が §6.1 の十進 payload なら整数 literal の規則を適用する。

値変換はこの節で定義する型の組について数学的な値を保ち、`x` が `T` で表現可能であることを precondition とする。型の組・引数形・値域が不適格ならその理由で拒否する。

`usize` と他の数値型の間でも、変換先で表現できる場合に限り値を変換できる。
整数の値変換から ptr provenance、`Storage`、BackingRegion identity は得られない。

### `byte` / `u8` conversion

`byte` はinteger familyではないが、portable codecのために`u8`とのexplicit total value conversionを持つ。

```text
u8(b: byte) -> u8
byte(x: u8) -> byte
```

両conversionはbijectionであり、全256 valuesに対してtotalである。

公開 source は上記の明示的な値変換の形を使う。`byte` は整数 literal の対象型にならない。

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

は同幅整数のビット列再解釈を表す概念記法。v0 での公開 source は Deferred とする。§5.6 の値を保つ変換に再解釈を含めない。

---

<a id="6-整数-literal"></a>

# 6. literal

## 6.1 整数 literal

v0 では bare integer literal を expression としない。

例:

```text
i32(-2)
u8(255)
usize(3)
m32(10)
```

整数 literal は、§21.8 に列挙する core 整数型の正確な綴りと、括弧内の十進 payload の組である。payload は十進数字列又は負号に続く十進数字列とし、数学的整数として対象型の値域と照合する。Array の長さの十進記法は型引数に属する（§25.2b）。

同じ core 整数型の綴りに通常の値式を渡す形は §5.6 の明示変換となる。例えば `u8(1)` は literal、`u8(x)` は値変換である。引数の個数・型・値域で失敗した経路から別の経路へ切り替えない。普通の callable の呼出しは §21.8 の字句 lookup に従う。名義型は、layout が一致しても整数 literal の対象型にならない。

wrap / saturate / modulo は行わない。

`i32(-2)` の負号は literal の payload に属する。同じ形式で signed minimum を表現できる。

## 6.2 `bool` literal

値式の大小文字を区別した正確な綴り `true` と `false` は、それぞれ厳密な core `bool` の真と偽を表す literal である。副作用や依存を持たず、通常の Copy および Discardable の規則を適用する。宣言・束縛と label の位置は §21.8 に従う。

`if` の型検査と分岐は §27.4、`assert` は §8.4 に従う。数値との暗黙変換及び `bool(y)` による数値変換は v0 の公開 source に含めない。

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

`&&`、`||`、`if` は lazy / conditional operation とする。`if` の公開形式は §27.4 に従う。`&&`／`||` の公開形式は次のとおり。

```text
bool_operand := selected_single_comparison | bool_term
bool_term    := '!' bool_term
              | '{' logical_expression '}'
              | bool_literal
              | lexical_value
              | selected_copy_field_read
              | ordinary_direct_call
logical_expression := and_expression ('||' and_expression)*
and_expression     := bool_operand ('&&' bool_operand)*
```

各項は厳密な core `bool` 値を一つ生じる。比較は既存規則で適格な一つの比較、literal は §6.2、lexical value は利用可能な普通の束縛の読出し、field read は §17.1 の選択済みの固定 Copy field の読出し、direct call は §18 の選択済みの通常直接呼出しとする。比較の両辺・call の実引数を含む各子式には、それぞれの型・source・効果・scope の規則を適用する。

論理式は `if` の条件、`let` の初期化、関数の結果式や `return` の値など、その式の使用を既存規則が認める位置で core `bool` 値を一つ返す。通常の `if (ready && probe()) { … } else { … }` で `probe()` がその位置で適格な bool 戻り値の直接呼出しなら、`ready` が偽のとき呼出しは0回、真のとき1回。call の効果は実際に評価された辺にだけ生じる。`assert` の述語には §8.4 の追加制約を適用する。

結びつく順は §5.2 に従う。`!` は二項演算より先、呼出しと field の参照より後に結びつき、`bool` を反転する。`if` の条件、`assert(...)`、型付き literal の括弧は各構文の区切りであり、式をまとめる丸かっこは無い。

到達する項を左から右へ一度ずつ完全に評価する。比較の左右も記述順に評価する。`&&` は最初の偽で偽、`||` は最初の真で真を返し、後続の項を評価しない。全項に到達した場合は最後の項の値が結果になる。

短絡で評価しない項にも、構文、名前解決、静的型、その文脈の適格性の検査を適用する。演算の評価時前提は、実際にその演算へ到達する全ての実行辺で成立する必要がある。`&&` の後続項には先行する全項が真の辺から、`||` の後続項には先行する全項が偽の辺から入る。その辺で同じ実値又は有効な memory version に結びつく失効していない事実を使える。すべての実行で評価されない項にも静的検査を適用する。既存規則で型と構文が適格な演算であれば、定数ゼロを除数とする場合でも、非ゼロの前提はその演算へ到達する実行辺で要求する。`false && (u8(1) / u8(0))` は静的に不適格である。丸かっこではまとめられず、商の型も `bool` ではない。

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

<a id="draft-1738-c832--one-contextual-h-read-root-unchecked-source-current_spec選択時の限定source採用"></a>

### exact-layout root の read 再貸出に対する局所構文

```text
operation_local_unchecked_read_root :=
    'unchecked' 'ref_from_ptr' '(' 'read' ',' ptr_name ',' stable_ref_name ')'
```

§3.2a で扱う完結した型の実 root に対し、§10.1 の read 再貸出を一回だけ修飾する。両引数は利用可能な字句束縛とし、実 source で発行された `ptr<T>` と、実 `LifetimeDomain` に対する現在有効な `ref<read,LifetimeDomain>` を要する。対象の同一性に型名や node の形を使わない。

引き受けられる証明は、実 ptr の対象がその実 Domain の下にある現在の live root であるという、真だが compiler が証明しきれない局所の前提に限る。範囲・整列・有効な表現、read access、実 ptr の由来、既存の stability loan、依存・scope を機械側で検査し、成立しないと判明した前提は拒否する。新しい権限、write、subobject の貸出、EndRoot、消費・解放責務の免除、scope 延長、隣接する操作への効果は生じない。取得した ref は実 stability loan に依存し、元の owner の責務は残る。

compiler はこの操作の位置と引き受けた条件を、compiler 自身が証明した事実と区別して記録し、検査・成果物・C17 の各層で維持する。証拠を保存できない経路は拒否する。§20.4 の ordinary-safe caller に対する責任は変わらない。名前解決は §21.8 に従う。

## 8.3 total checked API

予想される失敗は `Result`, `Option` 等の値として扱う。

`try_*` は operation を totalize し、failure を値として扱いたい場合に用いる。

## 8.4 assert

`assert(P)` は一つの `bool` 式を取る core operation で、結果は `unit`。名前は通常どおり先に字句束縛を解決する。core operation が選ばれた場合に、

> programmer がこの地点で P が真であると宣言する

operation である。

P が false なら contract violation / NewLang UB である。

実行モード:

- `contracts=check`: §7.4 に従って P を一度評価する。偽なら診断 trap、真なら `unit` を返して続行する。
- `contracts=assume`: runtime check を省略でき、compiler は P を仮定する。適格な P が真である責務と、P の評価で到達する演算の前提は適用する。

公開 source の `P` は、次の物だけで組み立てる。短絡で評価しない項も同じ。

- 型付き literal、`bool` literal、直接 lexical local の Copy 値、§17.1 が選ぶ直接 local の固定 Copy field の値
- 直接 lexical local の span `s` の長さ `len(s)`
- 上の値とその計算結果への、`iN`、`uN`、`usize` の `+` `-` `*` `/` `%`
- 選択済みの比較と、§7.4 の `!`、`&&`、`||`
- 項をまとめるだけの `{ E }`

一覧に無い物は Deferred。`P` の中の計算の前提は、どちらの実行モードでも、その計算に到達する辺で静的に示す。`P` 自身が真であることは、その根拠に使えない。

### fact propagation

正常な続行で使えるのは、P が真であることから従い、実値又は有効な memory version に結びつく事実とする。`A || B` が真であることだけから、個々の項が真であるとは仮定できない。

依存する mutation / call / alias effect が発生した場合、fact は conservative に invalidate される。assertion は author の前提として位置・実値又は memory version に結びつける。§§34.1、34.7 の値の前提には、その操作で使う実値と一致して失効していない fact を使える。source issuer、権限、解放責務の履行、scope の延長、raw byte の Defined、EndRoot の条件を満たした証拠にはならない。§20.4 の ordinary API では到達し得る全合法呼出しでその前提が真になる責務がある。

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
- 読み書きの権利。`initialize` が返した `ptr` は元の領域の権利、`ref` から作った `ptr` は元の `ref` の mode に従う権利

を必要な範囲で保持する。

性質:

- Copy
- Discardable
- persistent
- dangling になり得る
- misaligned / non-live location を指し得る
- dereference できない

§16.3 の固定フィールド型に限り、完結前の自己 header を `ptr<Self>` と `Option<ptr<Self>>` のために解決できる。値やアクセス権限の発行は型を完結させただけでは生じない。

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

compiler が同一 live root・Domain の関係を証明できない場合、§8.2 が選ぶ実 read 操作でだけ、そこに記載された条件を利用者が引き受けられる。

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

§3.2a で開始した実 root に、`ref_from_ptr(read,p,stable)` 又は `ref_from_ptr(write,p,stable)` を使う。lookup は §3.2a に従う。実 access、provenance、表現、currentness、同じ Domain と scope を確認する。stability loan は root の write access を供給しない。write ref は ordinary nonexclusive で、終了権限を持たない。write が成立しないときは拒否する。§8.2 の局所構文は read にだけ適用できる。

## 10.2 ref -> ptr

`ref -> ptr` は safe total operation とする。

生成された `ptr` は ref scope を越えて保持できる。その `ptr` から、元の `ref` の mode を超える `ref` は作れない。写し、移転、合流、関数の呼出しは、この権利を増やさない。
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

> **write authority で従属する subobject の状態を変えても、親の lifetime root は終了しない。**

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

この版の EndRoot では、実 Domain と排他的 capability の両方を compiler が確認する。§8.2 の局所構文は EndRoot に適用しない。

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

hidden dependency を transient value-flow node だけの property として扱わない。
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

`span<...,T>` parameter については、`Referent(...)` が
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

この版の公開 source には、普通の direct function に必要なこの節の責務を適用する。generic body、dependent call、callable の要約は将来の条件である。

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
§31.2 の宣言は、これらを許さない。これらをv0またはfuture FFIで許す場合は、その挙動を表すexplicit foreign-boundary contract / privileged transitionを別途定義する。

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

### 貸出の公開形式と適格性

| Source | capability の条件 |
| --- | --- |
| `loan_read(place) { \|r\| … }`／`loan_write(place) { \|w\| … }` | Available で live な直接 lexical local、又は §17.1 の一段の固定 `local@field` を、実際のアクセス権限に従って貸す。place の厳密な型と mode が scoped ordinary ref の型を決める。直接 lexical local の貸出は、その型について実 access と他の意味条件が成立する限り、例えば `usize` にも使える。 |
| `loan_read_ptr(p) { \|r\| … }` | 字句束縛 `p` の `ptr<T>` が、実際に生きている lexical local root の current incarnation と implicit governing identity を指すことを確認する。§§10.1、13.7 の hidden stability、整列・範囲・有効表現・read access・occurrence・依存を検査し、対応する scoped read ref を貸す。heap root の再貸出は §§3.2a、10.1 の実 Domain を使う。 |
| `loan_exclusive_read(life) { \|ending\| … }` | `LifetimeDomain` 型の Available で live な直接 lexical local の束縛 `life` だけを、§§12–13 の排他条件で貸す。競合が残る間は排他的 ref を発行できない。 |

§13.7 の暗黙の local lifetime authority は compiler が管理する。source からその Domain を指名して `loan_exclusive_read` の operand にすることはできない。

各形式の body は `{ |binder| … }` で、fresh binder はその scope 内だけで有効。body を一度だけ評価し、§19.1 の字句 block と正常結果の規則を適用する。貸出の不正な mode・place・body は拒否する。同じ綴りの通常呼出しとその名前解決は §21.8 に従う。一般の place 式・ptr 式・暗黙借用・範囲貸出・exclusive write の公開形式は Deferred。

`ptr_from_ref(r)` は、適格な ref の字句束縛から §10.2 の pointer token を得る形式である。元の location と provenance を保持し、元の ref の貸出そのものを延長しない。実値に残る他の scope・意味論・backing の依存を保持する。pointer token だけでは §10.1 の stability やアクセス権限を得られない。

直接 lexical local の貸出は §13.7 の implicit stability に依存する。貸出の scope が終わった後に、その ref を利用することはできない。ordinary write は §11.2 の非排他的な capability であり、unique ownership、`noalias`、lifetime の終了権限は生じない。複数の ordinary ref が同じ place を指す場合も、実操作と §13.5a／§13.5b／§17.4 の依存・競合条件で判断する。実 Domain の ordinary read は root の stability の根拠になるが、root の write access は §10.1 に従って別に確認する。

projection と reborrow は元の mode と依存を維持する。内側の貸出で live な外側の binder を使うときも、両方の実 scope と競合条件に従う。外側への Return・break・continue は §19.1 の貸出境界を越えない。

#### loan normal-result forwarding

貸出は、正常完了時に body の値を結果とする式である。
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

この節は将来の拡張条件を記す。新しい公開 primitive は Deferred。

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

take には上記の条件を compiler が確認する。§8.2 の局所構文は take に適用しない。実 source では、選択済み経路で初期化した実 root に対し、§3.2a の同一 Domain の排他貸出内で `let (value, empty) = take(p, ending);` を使える。lookup は §3.2a と同じ字句優先とする。各結果を独立に通常の scope・責務規則で処理する。初期化できる型や place の範囲は、この操作から広がらない。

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

`HeapArray<T>`（§3.2c）は、全要素が常に live な動的領域の持ち主である。その長さも状態の記述であり、権限を生まない。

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
aggregate_binding := 'let' TypeName '{' field_binding (',' field_binding)* [','] '}' '=' expression
field_binding     := field_name [':' binding_name]
```

をwhole-value destructuring bindingとして固定する。

例:

```text
let Pair { a, b } = pair;
let Lease { region: r, allotment: a, location } = lease;
```

このclosed formでは:

- aggregateは少なくとも1 fieldを持つ。
- patternはそのaggregateの全fieldをexactly once指定する。照合するのは `field_name` で、`binding_name` は照合に使わない。
- duplicate / missing / unknown fieldはcompile error。
- `field_name: binding_name` は、そのfieldの値を `binding_name` で受ける。`field_name` だけの形は `field_name: field_name` と同じ意味とする。
- 束縛名は互いに異なり、current lexical scope に対する fresh binding 名でなければならない。消費済みの束縛の名前も fresh ではない。
- 束縛名には§4.9および§21.8のordinary-name admissibility ruleを適用し、field名には適用しない。
  従って `let Type { unit } = expression` に加え、
  `let Type { match } = expression` 等もfield label自体ではなく、同名のreserved ordinary local bindingを導入しようとする点で不受理。
- field label `unit` / `fn` / `let` / `return` / `match` / `if` / `else` / `loop` / `continue` / `break` 自体を一般に禁止するruleはこの版では追加しない。
- rest / nested patternはこのformに含めない。
- RHSは一度だけ評価し、whole aggregate valueを得た後にdestructureする。
- RHSがordinary bindingのnon-Copy aggregateならそのbinding全体をconsumeする。
- RHSがCopy aggregateなら通常のvalue-useに従ってaggregate valueをcopyし、source bindingはAvailableのまま。
- fresh field bindingsはwhole destructuringが成功した後に一括してscopeへ導入される。途中のpartially-bound stateはobservableにしない。

これはtuple patternではなくnominal aggregateのfield-name based whole-value destructuringである。

§§16.4、21.4a の適格な明示適用型にも同じ規則を用いる。右辺の厳密な型と全ラベルを照合する。

`pair` が non-Copy ならこの destructuring は `pair` 全体を consume し、
fresh bindings `a`, `b` を生成する。

aggregate field が Copy の場合は、aggregateをconsumeせずfield valueだけをcopyしてよい。

例:

```text
let fd_copy = file@fd
```

`fd` が Copy なら `file` は Available のままである。

上記は Copy field read の概念例である。実際の投影の基点・型・scope は §17.1 に従う。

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

§28.6は将来のdefining-module-private representationを
no-foreclosure design directionとして明示するが、
現在のone visibility domainへ新しいprivate access enforcementを導入しない。

この版は一つの visibility domain を持つため、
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

§21.4aで選択するexplicit applied nominal constructionにも同じwhole-value規則を適用する。他の型適用、構築や宣言sourceの一般化はこの例外に含めない。

§16.4 の普通の積では、同節が選んだ式の位置で適格な名義型又は明示適用型に、名付き全体構築の規則を適用する。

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

同じ unit に自己 pointer のある型、普通の Copy product、§26.1 の具体 sum、ordinary non-generic function を置ける。それぞれの宣言と内包する型の規則に従う。§§16.4、21.4a の型選択をここで広げない。

### 16.3.7 実責務を運ぶ monomorphic product

既に正当に得た concrete `Allocation`、`Storage`、`LifetimeDomain` と、§16.4 で field として適格な完成済み storable Copy 型を持つ nonrecursive named product を宣言できる。加えて、実 root の locator を運ぶ carrier では、§18.1c の `Owner.original` のように、既に source に適格な型の実 `ptr<T>` を field として保持できる。この locator は Copy 積の型の選択とは別で、元の権限との対応を新たに発行しない。実際の初期化子を一回ずつ通常の value-use で用い、全ラベルを一回ずつ指定して §16.2 の完成した全体を作る。constructor で元の Allocation と ptr が同じ root の責務であると推定せず、その関係が必要な操作で、実現した世界の事実を §18.1a に従って証明する。

§16.1 の whole named-field destructuring、普通の fresh binding、ordinary non-generic direct function の by-value 引数・結果、§26.1 の既に選択した concrete sum と、§26.26a の `Option` の payload として用いる。実際の field の権限・依存・provenance を保存する。§16.4 の Copy product とはその型条件で区別し、非 Copy field の部分移動や implicit cleanup は行わない。§3.2a は Discardable を要するため、この経路で非 Discardable な carrier の heap lifetime を新たに開始できることは意味しない。core `OneBacking` の発行は §3.2a に従う。

この積の field に §3.2c の `HeapArray<T>` も使える。`HeapArray<T>` だけを責務として持つ完成した積も、同じように field に使え、入れ子の深さで決めない。責務、全体の移転、部分移動の禁止は、外の積にそのまま掛かる。`HeapArray<T>` を持つ完成した積 `S` は、普通の非 generic 関数の `ref<read,S>` と `ref<write,S>` の仮引数で借りられる。

### 16.3.8 自己 pointer 型と普通の Copy 積の混在

同じ unit の recursive product・Copy product・ordinary function の混在は §16.3.6 に従う。それぞれの型・実フィールド・place を独立に解決する。

<a id="164-draft1747--ordinary-by-value-copy-nominal-products"></a>

## 16.4 普通の Copy 名義積の値渡し

### 宣言・完結と適格な型

```text
ordinary_product_decl :=
    'struct' nominal_name '{' member_decl (',' member_decl)* [','] '}'

member_decl := field_name ':' member_type
```

固定フィールドを一つ以上、重複しないラベルで宣言する。省略形の全体パターンで同じ綴りの局所束縛を作るときは §16.1 の束縛名の規則も満たす。unit は適格な普通の積・§21.4a の family・ordinary non-generic 関数をそれぞれ置ける。型と関数の登録は宣言順に依存しない。実行 entry は §28 の規則に従い、entry のない unit も検査する。

§28 の同じ意味的単位に関連する名を集め、重複を検査してからフィールド型と関数署名を解決する。同じ単位の後方の宣言を参照できる。フィールド型は宣言の型環境で解決する。値渡しの内包関係は有限で閉路がなく、積の定義と使う具象 family は、署名と各本体の独立検査に先立ち完結している必要がある。未使用でも、不正な型適用、未解決名、重複宣言・ラベル、閉路、不完全な定義を拒否する。整合した型とフィールドは一度だけ登録する。失敗時は部分的な型、関数、発行済み値を公開しない。前方宣言構文は要らない。

フィールドには、既に source に適格な storable scalar（signed、unsigned、modular、`usize`、`bool`、`byte`、`unit`）か、適格で完結した普通の積を使う。積は具体的な普通の積又は既存 family の明示適用である。§16.3 の、自分への link を持つ完成した積も使え、その `ptr` の由来は、外の積を Copy・移転しても変わらない。ここで選ぶ Copy 積の field に sum、`ptr`、Array を置く形式は Deferred。family は未使用でも定義を検査し、具象化では §21.4a の実引数を登録済みフィールド型に代入して、各型と target layout を確かめる。宣言と順序付き実型引数が型を識別する。記憶表現や等しい値から型を同一視しない。積と構成要素は §§4.2、4.5–8、21、23 の Sized・Copy を満たす。Copy は Discardable を含み、適用される名義型の強い制約を保つ。無制約の Sized 仮引数の Copy を仮定しない。フィールドは実型と宣言 index で識別する。

### source と値の操作

適格な普通の積又は明示適用 `F<A>` は、別の普通の積のフィールド、名付き全体構築・全体パターン、普通の non-generic 関数の値渡し引数・戻り値に使える。各 initializer は独立に適格な式であり、実フィールド型と厳密に一致する必要がある。型注釈、変換、関連名は各規則に従う。

- §16.2 の全体構築は全ラベルを一度ずつ指定し、初期化子を記述順に一度ずつ評価する。値を名前で実フィールドへ対応づけ、完結した値を作る。
- §16.1 の全体パターンは厳密に同じ名義型の右辺を一度評価し、通常の Copy を行う。全ラベルを一度ずつ指定し、新しい束縛をまとめて登録する。
- 生きていて Available な局所束縛又は値渡しの仮引数 `local` では、`local@field` で実子の現在の package を Copy できる。`loan_write(local@field) { |w| … }` は、元の配置、実子、incarnation、現在値、権限、依存を確認して、字句 scope 内に非排他的な write ref を作る。合法な `replace` は実旧値を返し、固定 incarnation と影響のない sibling を保ち、子と親の現在値を更新する。子の値を先に局所へ Copy 又は全体分解してから、その局所を投影できる。連鎖投影や任意の式、ref 又は ptr を基にする新しい投影は加えない。
- Copy は元の値の可用性と依存を保つ。新しい配置の root と子は新しい incarnation を持つ。型、値、layout が同じでも元の配置の権限は得られない。

### 直接呼出し・対象・証拠

§§13.5c、18、19 の選択済み直接呼出しに適用する。適格な値渡し位置に任意個の厳密な積型を置ける。戻り値にも適格な積を選べる。他の位置と権限を運ぶ値との合成は既存の各規則による。実引数を記述順に一度ずつ評価し、実型に一致する仮引数に Copy を新しい局所として渡す。正常な末尾値と `return` は厳密な結果型を満たす。呼出し元の元値は Available のままであり、各呼出しには実 activation と配置がある。使用されない本体も型付きの記号的仮引数で独立に検査する。実呼出しでは、実 package・依存、仮引数、効果、結果、各出口の状態を対応づける。Copy の子の書換えで元の値は変わらない。貸出や返却は依存の検査を省けない。

実 target と宣言 index のある実構成要素から、有効な size、alignment、範囲、非重複とフィールドの対応を求める。§23 は検証された対応表の下で実装による記憶順の選択を許す。padding は意味値の一部ではない。直接 C17 では、`usize` を担う `size_t` などについて実 target の範囲・size・alignment を確認し、実フィールドとコンテナの配置を確認する。仮定が欠ける又は矛盾する場合は checked output を発行しない。これらは対象側の条件であり、公開 offset、記憶順、ABI、FFI の選択は行わない。

checked artifact の証拠では、単位、型、実フィールド、実 source の値、元の配置と子、初期化と呼出し順、仮引数・結果、scope と効果を、同じ issuer と world に対応づける。既往の rollback を保ち、未検証の source／backend 対応を、実際の規則違反と区別する。§16.3 の再帰積・実権限を運ぶ積とは、同じ単位でも各カテゴリの意味と適格性を保つ。失敗した普通の構築を別の特権操作へ読むことはできない。ここで選んだ型のほかに、新しい Array／sum／pointer／ref／span、住所 token、affine member、generic call、部分 move、field-by-field 初期化や別コンパイルの source はこの選択から生じない。


---

# 17. typed location projection

## 17.1 live aggregate field

完成した fixed aggregate の field identity は、解決した名義型と field declaration index に結び付く。別名、物理 offset や field 名の一致で sibling の identity を同一視しない。actual parent、current incarnation、live child、access と surviving dependency を特定して射影する。

| Source | 条件と結果 |
| --- | --- |
| `local@label` | live な direct lexical local 又は by-value formal から、actual fixed child の Copy current package を得る。親の available な値と依存を維持する。 |
| `loan_read(local@label) { \|r\| … }`／`loan_write(local@label) { \|w\| … }` | §13.8 の適格な lexical place について、使う mode に必要な actual access がある場合に、その fixed child の scoped ordinary ref を得る。 |
| `r@label` | scoped ordinary ref の binding 又は formal `r` から、実際の fixed child に同じ mode の ordinary ref を導出する。parent loan、governing lifetime と actual field の依存を保持する。 |
| §17.4 の ordinary ref 操作 | 実際に得た fixed child の ref に §17.4 を適用する。direct の `r@label` を実参照の引数に書ける。 |

この節の source は上記 §16.3／§16.4 の完成した型のうち、current な Copy fixed child に適用する。§3.2c の `HeapArray<T>` の field には、`r@label` と、`loan_read(local@label)`／`loan_write(local@label)` だけを適用し、得た ref は `array_span` と、§3.2c の「持ち主の入替え」の操作にだけ使える。`HeapArray<T>` を持つ積の field（§16.3.7）も同じ書き方で借りられ、得た ref は、深さによらず、その積を直接借りた ref と同じに扱う。ordinary ref 操作には §17.4 の条件を適用する。actual child を値で読むときは Copy の関係を保つ。通常の ref の mode は、親の mode や実裏付けより強くならない。ordinary write の独立適格性は §11 と §13.8 に従う。core call の解決は §17.4 に従う。

`replace` は actual 旧値を返し、固定フィールドと enclosing root の incarnation を保つ。Change の対象は選んだ child と必要な祖先の current fact。sum field の全体を置換した場合には §26.7 に従い旧 occurrence を終了して該当する新しい occurrence を開始する。既に別であると証明した sibling の値と occurrence は保つ。効果を受ける place への依存を持つ capability が live な場合は、通常の競合条件で拒否する。caller-visible ref を受け取る known direct helper でも actual projection・mode・caller scope と effect を各 call で照合する。

一段の `@` は actual lexical place 又は actual scoped ref を基点とする。 `ptr<T>@label` の暗黙 dereference、`r.label`、chained projection、ref の escape、read から write への格上げ、partial move、field 自身の独立 EndRoot はこの source 形式で選ばない。

## 17.2 ptr field projection

この節は compiler 内部の location 導出を定める。元の ptr から field ptr を直接得る公開 source は Deferred。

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

たとえば、次のような部分初期化は考えられるが、

```text
pair_slot.with_field(.a) { |a_slot|
    initialize(...)
}
```

は v0 の公開操作として選ばない。

理由は、`initialize` がfresh lifetime-rootを開始するという§14の意味と、
完成後のfixed fieldがindependent lifetime rootではないという§3.6 / §14.4の意味を
追加transition無しで両立できないためである。

ordinary safe constructionは§16.2のwhole semantic value + whole `initialize`を用いる。
動的な occupancy については §15 を参照する。

FFI / localized `unchecked` codeがuninitialized aggregate storageの一部bytesを書き換えること自体は、
field subobject lifetime-startまたは`PartiallyLiveAggregate` stateを意味しない。
§14.1のfuture extension pointでcomplete typed rootを開始する条件が成立するまでは、safe coreから見たtyped occupancyはemptyのままである。

## 17.4 read / replace / store / swap

**Provisional**

### ordinary ref で使う公開 source

§§3.2a、13.8、17.1、25.9、26.1 と、選択済み関数の仮引数から得た実 ordinary ref に、以下の同じ規則を適用する。ref は、その型・place・元の access に対して current で scope 内にあることを確認する。実引数は §18.2 に従って記述順に一度ずつ評価する。名前は字句優先で解決し、その名前の字句束縛がない場合に表の core operation を選ぶ。型・権限・競合・依存の検査に失敗した呼出しは拒否し、別の解決に戻さない。

| 公開 source | 条件 | 結果と状態 |
| --- | --- | --- |
| `read(r)` | 実 referent に ordinary read access があり、実型 `T` が Copy である。 | current value package を依存ごと Copy して返す。元の状態を保つ。 |
| `replace(w, v)` | 実 `ref<write,T>` の write capability と実 access、旧値を返すための read access がある。`v` は厳密に `T` の適格な新値。 | 同じ place に新値を置き、実旧値を返す。 |
| `store(w, v)` | 実 `ref<write,T>` の write capability と実 write access があり、`Discardable(T)` が成立する。`v` は厳密に `T` の適格な新値。 | 実旧値を返さず一つの更新として処理し、`unit` を返す。 |
| `swap(a, b)` | 同じ厳密型 `T` の current live place に対する二つの実 `ref<write,T>`。異なる place では実値の受渡しに必要な read／write access がある。 | 異なる place では両値を一つの遷移で交換する。同じ place なら実引数の評価後、状態を変えない。`unit` を返す。 |

`HeapArray<T>` そのものと、それを内包する型の place は、どこから得た ref でも、`replace`、`store`、`swap` の対象にしない。ただし、`HeapArray<T>` そのものの place は、§3.2c の「持ち主の入替え」の条件で `replace` できる。

各操作の競合・依存の保存と失効は §§13.5a、13.5b に従う。ref の入手経路ごとに read／write の mode や実 access を再確認する。この表から新しい ref の発行・scope の延長・EndRoot は生じない。raw backing の byte 操作は §24 の規則に従う。

`replace` と `store` は **lifetime-preserving value transition** であり、§13.5a の hidden dependency を含む current semantic value package に対して行う。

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

ordinary **non-generic** function declaration の公開形式を次に示す。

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
  §21.8 の distinguished core 綴りと構造語を使用できない。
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

C から呼べる関数は、§31.1 の `export(c)` の形で宣言する。C の関数を呼ぶための、本体の無い宣言は、§31.2 の `unchecked extern(c)` の形とする。

普通の積では、適格な名義型・明示適用型を値渡しの引数・結果の型に使える位置を §16.4 で定める。普通の評価、新しい仮引数束縛、scope と退出の規則を適用する。

§26.1 で選ぶ concrete closed sum は同節に従い、この ordinary function の by-value parameter と result に使える。既存の評価順、formal、通常の scope と退出の規則を適用する。

§25.2b の適格な `Array<T,N>` も、この普通の非 generic 関数の値 parameter と result に使える。引数と formal、返す値と result 型の実 `T` と `N` はそれぞれ厳密に一致させる。通常の全体値の Copy で元の値は Available のまま、callee は fresh formal を持つ。配置、依存、正常な尾部と明示 Return、異常時の責務は §§13.5a、18.2–8、19、27 に従う。値の受渡しから caller の元の Array への貸出は生じない。

`span<mode,T>` と `Option<span<mode,T>>` は、§25.11 が選ぶ要素型と条件に従い、この普通の非 generic 関数の parameter に使える。result には使えない。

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

普通の非 generic 関数は、数値型、`bool`、`byte`、完成した積への `ref` を仮引数に使える（`exclusive ref` は含まない）。固定 Array への `ref` は §31.1、直和への `ref` は §§18.1c、26.14a、`LifetimeDomain` や C の型など、そのほかの節が仮引数に選ぶ `ref` は、その節に従う。どの節も選ばない `ref` の仮引数を「一般の ref formal」と呼ぶ。

definition-time には、actual の対応を仮定しない独立した symbolic formal と、実際に使う operation の有限な相対条件で本体を検査する。fixed field の read／replace と結果の受け渡し、元の ptr／Allocation／Domain を使用する明示終了・解放の範囲で、currentness、実 Domain と backing、loan、全占有範囲と正常出口の条件を記録できる。EndRoot と backing の解放は別の操作である。実 grant が既にある場合に限る end-and-release の caller では、少なくとも以下を全て検査する。

- 実 ptr の provenance、範囲、対象の current live incarnation。
- 元の Allocation がその BackingRegion に属し、元の Domain がその incarnation の実 governing Domain であること。
- unique な typed occupancy と競合する raw claim／loan の不在。EndRoot 後に元の全範囲が回収できること。
- 各実引数の availability、必要な access、実際の effect と依存。scope の終了や明示した EndRoot に抵触する能力を残さないこと。

全ての actual call で、この条件と各出入口の post-state に出る元の対応を §§13.5a–c、18.2–8 に従って実引数へ代入し証明する。数値が等しいこと、同じ型、同じ struct の field にあること、別辺の事実、`Unknown` は必要な証明の代わりにならない。独立定義の検査又は実呼出しで証明しきれない操作は拒否する。source に一般的な `requires`、実 storage の発行を仮定する署名、間接／再帰呼出しを導入するものではない。

## 18.1b live root と別に配置される値の移転

§16.3.7 の完成した carrier は値に属する非 Copy の責務だけを whole move し、そこから ptr が指す別の実 root の場所や生存期間はそのまま保持する。known direct call は fixed field の実旧値やその更新と、carrier の実結果を §§18.1a、18.5–8 に沿って別々に照合する。リンクを書き換えた事実から ownership を得ることはできない。元の live root・Allocation・Domain を運ぶときは、それらが呼出し前から実在し、発行した元が一致している。head 側の ref を借りる操作の結果に、終了する head の loan を暗黙に含めない。

## 18.1c 明示した保管先への引き渡し

通常の経路は、completion した carrier と §26.1 の利用者定義 closed sum、又は既にその carrier に対して使える具体 sum を使う。実際に得た available な全体を新しい variant に移し、保管先を貸して `replace` する。受け取るべき結果は、実際に取り除かれた旧 sum である。失敗側と通常出口の全責務を明示し、旧 sum が non-Discardable なら全体を受け取り、exhaustive match で実 payload を処理するか whole value のまま返す。保管先では Place と sum root を保つが、旧 Active occurrence は同じ variant の書込みでも終了する。旧 occurrence に依存する参照、終了する callee loan、又は Unknown な別名状態から実結果の権限を得ることはできない。

この一つの保管先を更新して旧値を返す ordinary non-generic known direct helper には、その保管先の具体型 `Holding` と同じ型の `ref<write,Holding>` formal を使える。実 caller は §26.1／§13.8 で ordinary local の whole sum を実際に貸し出し、書込みと実旧値の返却に必要な access と scope・alias 条件を証明する。独立の本体検査で、実 owner の移転、当該 place の一回の whole replace、実 displaced value の nonescaping return を対応づける。実旧値を返すこの役割には、それ以外の place の変更、確保や解放、保管先 ref の逃避を含めない。この formal の選択を別の参照型又は任意の ref signature へ広げない。Copy な直和への ref の仮引数は、これとは別に §26.14a が選ぶ。

例えば、実 ptr と元の権限を field に持つ通常の `Owner` を構成できるとき、保管を任された関数は `replace` の実旧値を caller へ返せる。

```newlang
struct Node { next: Option<ptr<Node>>, previous: Option<ptr<Node>>, key: u8 }
struct Owner { original: ptr<Node>, capacity: Allocation, life: LifetimeDomain }
sum Holding { Empty, Held(Owner), }

fn deposit(sink: ref<write,Holding>, owner: Owner) -> Holding {
    replace(sink, Holding::Held(owner))
}
```

実 call では `sink` の current placement と必要な access、旧値の取出しとの競合、`owner` の availability と結果に残る依存を照合する。元の実 root を保持したまま保管する場合は、実 owner の各元の相関を維持する。caller は返された実 `Holding` を通常の exhaustive match で処理する。`Empty` を受け取っても、sum の static non-Discardable が変わることはない。保管した実 `Held` を後で取り出した場合、terminal の成立は actual root と元の権限を §18.1a で再び照合する。これは source 契約であり、compiler conformance は別に確認する。

## 18.1d 既存の non-Copy package の全体移転

この節は、§3.2 と §§18.1a–c の既存の source 経路が与える、完結した non-Copy package の受取り・移転・使用を定める。本節と §18.1e が明示する位置では、移転・relay・IF／Return の適格性を本節と §18.1e で判断する。§3.2 と §§18.1b–c の closed な source 記述にある該当位置の制限に優先する。この適用範囲の外では各節の source 制限を適用する。既存の source 経路も引き続き選択される。

対象は、その元の Allocation に対応する全範囲の raw Storage を型付き初期化前に保持する package と、既存の producer が返した、live typed root の元の ptr・Allocation・Domain の関係を保持する package である。後者を caller がその次の binding や relay に移すには、元の head 側の貸出が閉じ、caller が実結果を受け取っていることを要する。移転の入口は、既存の発行経路から実際に得た全体が Available であることと、置き場所の終了・開始と退出の証明が成立すること。型の綴り、フィールド数、アドレスの一致、移転回数はその証明にならない。allocation、root の開始、custody、terminal の各操作には、それぞれの既存の適用条件を用いる。

既存 producer の正当な本体は、同じ実引数から同じ全体を構築し、tail expression 又は明示した Return で結果にできる。その全体を fresh local に移してから結果にすることもできる。この処理は producer の実行中に行う。caller 側の後続移転に必要な head 側の貸出終了を、producer 内部の戻り方の前提にはしない。どの場合も元の Change と Reset の効果、退出時の成立条件が同じである。

ordinary binding への移転と、独立に検査した ordinary non-generic な direct relay を、有限で循環のない値の流れで合成できる。relay は解決済みの同じ具体型の実引数を値で一つ受け取り、実際の formal の全体を tail expression 又は Return で結果にする。途中で全体を ordinary local に移してよい。relay 内の効果はその全体の移転に限る。定義では symbolic formal を用い、型から発行済みの権限を仮定しない。各実 call では定義の証明を actual、formal、結果、caller に対応させ、同じ元の package の移転を確認する。引数の評価順序、普通の同一型の照合、明示的な whole destructuring と後続操作の適用条件に従う。実引数が既に Consumed、別の package、又は確定していない対応であるときは、その実引数に対する義務を満たさない。

各値使用は §§4.7、13.5a–c、14.5、16.1、18.2–8 に従う。source の binding を消費し、移転元の value-place の生存を終了して、移転先に新しい placement を開始する。値に属する Allocation、Storage、Domain、ptr provenance と依存関係は一緒に移る。値が指す別個の backing や root の生存・governing Domain はその操作では変わらない。移転元の place 自身を指す ptr は付け替わらない。終了する place、Domain 値の移転又は lexical scope と競合する live loan や、終了する scope に依存する結果は拒否する。普通の exclusive reborrow と lifetime-preserving replace はそれぞれの既存規則に従う。

Copy の選択値による exhaustive match でも、各正常辺は実 incoming package の可用性を揃える。各辺が一度ずつ同じ package を処理する構成と、全辺が Available のまま合流後に一度処理する構成を許す。実行される辺だけが実際に消費する。独立した別の責務は保持される。選択値の型・値では owner の証明は得られない。

§16.3.7 の実 carrier にも、ordinary binding への whole move と同じ具体型を運ぶ transparent direct relay の規則を適用する。後続の実権限確認、非透明 helper の実効果、別元の選択は §§18.1a–c と §18.1e の成立条件に従う。

## 18.1e non-Copy の IF 結果と Return

§18.1d の同じ live root を指す完結した package、又は実際に成功した互いに素な全範囲の pre-slot grant のうち一つを、ordinary IF の正常辺から全体で返せる。後続の確保を行う時点でも、それまでの full raw grant の責務を保持する。後続の確保が失敗した場合は、それまでに成功した実 grant を pre-slot で明示的に解放できる。

raw grant の選択は lexical IF 内、又は同じ具体型の実 grant を値で受け取る independently checked な ordinary non-generic direct helper 内で行える。helper の他の入力は選択に使う eligible Copy 値であり、caller に見えるすべての効果は、選んだ元の grant の移転と、選ばなかった元の grant の明示的な解放に限る。定義は symbolic packages と相対条件で検査し、実 call で actual binding、別個の backing、元の権限、各効果と実結果を対応づける。

同じ live root の IF では、どの到達辺も同じ元の実 live root と対応する権限を保つ。終了する貸出や元の place への依存が残る移転は拒否する。IF の実結果には通常の全体分解・移転・端末操作を使える。この IF 専用の helper signature は選ばず、§18.1d の transparent relay を使える。

条件と実行する腕は §27.4 に従う。正常に終わる腕は実際に Available な全体を IF の新しい置き場所へ移す。§19.1 の許す `return expression;` は enclosing function の実結果に全体を移し、退出する lexical construct の正常結果・可用性・memory の合流には入らない。正常辺が一つならその辺の状態で続き、ゼロなら正常結果も継続も存在しない。Return と通常の tail completion の両方で §§18.5–8、27.9 の退出責務を確認する。貸出と nonescaping callable の Return 境界には既存の規則を適用する。

各正常辺で外側の non-Copy 束縛の可用性を一致させる。result と package の由来、依存関係、lifecycle と caller-visible memory は同じ incoming edge に対応づけ、実 call の結果と post-state に対しても同じ対応を保つ。後続操作は到達可能な全 world で、それぞれの実際の元の権限を用いて成立させる。§13.5a の合流を近似する場合、別辺の事実・同じ型・数値アドレス又は相関を失った `Unknown` から、現在の権限の証明を得ることはできない。

元の raw grant を選ぶ場合、各該当出口で実際に選んだ元の全体が続き、他の実 grant は正しい元の Allocation と全範囲の Storage を用いて明示的に解放する。pre-slot 解放は §3.2 の live BackingRegion、全範囲の一致、有効な slot・typed root・競合する claim や依存関係の不在を要する。最初の失敗で grant は生じず、後続 allocation の失敗では、それまでに成功した grant の責務が残る。二回の試行なら、実際に成功した 0／1／2 個に対応する責務をそれぞれ一度処理する。選んだ全体を受け取った側は、既存の exact slot から初期化して終端まで責務を果たすか、上記の pre-slot 解放を行う。

live root を持つ完結した package は、有限個の到達辺の合流（IF、MATCH、`break`、`continue`）又は関数の出口（tail と `return expression;`）で、そのうち一つを全体として選べる。元の live root は辺ごとに異なってよい。各辺が渡す package は、その辺で Available で、`ptr`・`Allocation`・`LifetimeDomain` の対応を同じ live root について証明できるものとする。一つの package が二つ以上の live root を持つ場合は、この対応が live root ごとに一対一で成り立つものとする。その辺で内容を変えた物、分解して組み直した物、root を作り直した物、新しく確保して作った物も同じに扱う。選ばなかった package の責務は、その辺で既存の操作により終えるか、外側に残して全ての正常辺で可用性を一致させる。結果は一つの package で、責務も一つである。合流の後の操作は、結果、その内容、内容にある `ptr` の対象、選ぶ前に得た `ptr` の対象について、到達し得る全ての辺で成立しなければならない。既存の確保操作のほかによる新しい core grant の発行と、consume 後の refund は Deferred。この制限は、本節の live root と raw grant の package についてのものである。§26.26a の持ち主を運ぶ値の IF・MATCH・Return には §§26.24–26、27.3–4、27.9 を適用する。持ち主の値をくり返しで運ぶ時は §§27.5–8 を適用する。失敗の腕で持ち主を返すことは refund ではない。呼ばれた側が、消費していない値を、結果として移し返すだけである。§16.3.7 の通常の carrier 構築と §27 の同じ affine package の移転は各節に従う。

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
この版のreturn-enabled source profileはそこで継承を停止する。
そのcontext内の `return expression;` は本closed profileではsource-admissibleとしない。
これはfuture callable/loanのnon-local return policyを恒久的に禁止する決定ではない。
inline callable は §19.4 の正常な末尾で invocation を終了する。専用の `leave` は Deferred。ordinary exact-layout 経路の貸出の source は §13.8 に従う。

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
terminator後のsourceをnormative error / warningとするunreachable-code policyはこの版では追加しないが、
unreachable textからterminator後のnormal availability/stateを捏造してはならない。

## 19.2 nonescaping callable block

この版の公開 source に、inline nonescaping callable block を使う位置は無い。§§19.2–19.5 は、後の版で選ぶ時の意味条件である。§25.2a の `consume_array` の consumer 位置、一般の callable 型・利用者定義 formal・forwarding と専用 `leave` 構文は Deferred。inline block の形は次のとおり。

```text
{ |x: T| ... }
```

の形を持つ。

callee は call の dynamic extent 内で zero or more times synchronous に invoke できる。

- retain できない
- return / global / persistent field へ保存できない
- 将来 forwarding を選ぶ場合も、元の dynamic extent と依存を越えない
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

は将来の明示構文の概念例であり、選ぶ場合も current callable block invocation だけを終了する。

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

追加の caller obligation を扱う意味条件を示す。一般の `requires fn` 宣言や呼出しの公開 source は Deferred。ordinary safe API の責任と、§8.2 で選択済みの操作の局所条件は適用する。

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

この版の利用者定義 generic は §21.4a の名義積 family の明示適用である。core type／operation の実構文は各操作に従う。generic 関数・generic sum・推論・dependent associated lookup の公開 source は Deferred。

すべての generic type parameter は v0 では `Sized` とする。

実装方式はまず monomorphization を想定する。

## 21.2 generic T の既定能力

generic `T` について:

- value transfer / consume 可能
- compiler 内部の記号的な size／alignment の証拠を利用可能。公開 source の `sizeof(T)`／`alignof(T)` と公開 layout query は §23.1 の Deferred に従う。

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

名義 family の定義を使用の有無によらず検査する。以下は将来 generic 関数 body を採用するときも維持する定義時検査の条件である。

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

<a id="214a-draft1745--first-explicit-nominal-family-construction-and-whole-value-use"></a>

## 21.4a 名義 family の明示適用と全体値

### 宣言と型の完結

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

非空のリストは既存の comma 区切りを用いる。個数・型・source 適格性は構文を認識した後に検査する。各 family 宣言は Sized な型仮引数を一つ持つ。自己再帰を含まず、§16.4 の普通の名義積と同様に、重複しないラベルを持つ固定フィールドを一つ以上宣言する。フィールド型には仮引数そのもの、又は §16.4 で既に適格な具象型を使う。フィールドの数、順序、ラベル、特定の具象型の有無を family 固有の条件にしない。既存の §28 の字句型環境に宣言 F と仮引数 P を別々に登録する。非依存フィールドは定義の環境で解決し、仮引数への参照は同じ P に結び付ける。P は宣言外へ流出しない。初期化子や最初の実引数で定義中の型は解決しない。

使用がなくても定義の構文・型・束縛・重複・個数と、有限で非再帰の Sized 構造を検査する。仮引数が提供するのは §21.1–2 の移送・消費と記号的な size／alignment である。無制約な仮引数に Copy／Discardable、比較、serialization を仮定しない。既存の §4.7 と §21.4 の定義時検査を保ち、実引数の Copy で不正な定義を補えない。型注釈、型別名、任意の generic function call や型適用位置は本節だけでは加わらない。

具体型の同一性は `(F, 順序付きの解決済み型引数)`。登録済みの型式へ実引数の型を代入して各実フィールド型を求め、§4 の性質と §23 の target layout を導出する。仮引数に対する性質は代入前の式として保つ。同じ具象型を使う別の構築で型 ID を増やさない。異なる宣言・型引数（例 `u8` と `byte`）は、幅・配置・表現・値が同じでも別の型。実型と宣言 index がフィールドを識別し、実配置・現在値・由来・Allocation・Domain は値と実権限から別に確かめる。monomorphization と物理 carrier の共有は、型と必要な検査を保存する場合に許される。構造や表現からの fallback、暗黙の数値変換、固定 ABI はない。

### 明示適用と普通の値渡し

<a id="214b-draft1746--one-additional-usize-argument-in-the-nominal-family-source-envelope"></a>

実型引数には解決済み core 型 `u8`、`byte`、`usize` を選ぶ。これらの明示適用は §16.4 と同じ完結・全体構築・全体分解・ordinary non-generic の値渡しに従う。実フィールド型と厳密に一致する独立に適格な初期化式を、記述順に一度ずつ評価する。型の適用、局所束縛、構築、全体分解の数や配置による特例を設けない。`byte` の値は §5.6 の変換など選択済みの式から得る。`usize` は対象上の値域を保ち、幅の等しい別型と区別する。

証拠では実 family・型引数・layout・各初期化の値と由来・配置と実子・受取り先を対応づける。定義や実型・field の検査が失敗したときは、別の型へ読み替えたり部分的に登録したりしない。実 target は §23、直接 C17 の型・layout 検査は §16.4 に従う。ここで Array・ref・span・raw に別の型適用や権限発行を追加しない。

## 21.5 dependent named function call（Deferred）

以下の §§21.5–7 は将来の設計条件を記す。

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

将来の associated registration の surface は未選択だが、
registration自体はexplicit semantic relationであり、偶然同名のfree functionをcandidateにしない。

future module systemでは、このassociated setのregistration locationを
dispatch nominal typeのdefining module/homeへ制限してよい。

ただしmodule導入によってcandidate ownership ruleそのものを変更しない。

外部 nominal type に新しい semantics をopen-endedに追加するmodelはv0に含めない。
必要なら nominal wrapper / newtype を使う。

## 21.8 ordinary / future qualified lookup

v0 では ordinary non-dependent name を、一つの compilation unit の字句 namespace から解決する。

### distinguished core 綴り

次の正確な綴りを ordinary lexical namespace に宣言・束縛として導入する source は、導入位置で拒否する。§4.9 の `unit`、§6.2 の bool literal、§5.6／§6.1 の型・変換・整数 literal を、周囲の宣言から独立して決めるための規則である。

```text
unit true false
i8 i16 i32 i64
u8 u16 u32 u64
m8 m16 m32 m64
usize byte
```

関数名、formal、local、loop parameter、貸出 binder、multi-result receiver、分解・match の payload binder など、普通の字句名を導入する全ての位置に適用する。型の位置の整数型と `byte` は該当する core 型に確定する。値式の `true` と `false` は literal で、`true()` や `false()` は呼出しとして不適格。整数型と `byte` を先頭に持つ括弧付きの式は §§5.6、6.1 で判定する。

field や variant の label は、実型を解決した後にその型の label namespace で解決する。`s@true` や `Flag::true` は該当する field 又は variant を使う。既に選択した sum の match での variant pattern も、scrutinee の型が決める実 variant label を使う。label と同じ綴りの普通の束縛を受け手として導入する形には、上の導入制限を適用する。`bool` 値そのものを対象にする literal pattern は Deferred。

この集合以外の普通の名前は字句優先で解決する。lexer の token class は実装で選べる。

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

上に定めた distinguished core 綴りは、型又は値の意味を直接決める集合である。ここで列挙した構造語は文法の区切りや構文の開始・終了を決める。`ptr`、`ref`、`read`、`write`、`exclusive`、`using` 等は、それぞれの type／loan 構文上の位置の規則に従う。

<a id="draft-1738-c832--contextual-unchecked-without-global-name-reservation-current_spec選択時の限定source採用"></a>

### contextual `unchecked` と名前解決

`unchecked` は通常の名前として使える。expression context の `unchecked ref_from_ptr` だけは §8.2 の専用構文の開始となる。開始後の不正な mode・arity・operand、又は実 core 以外の解決を拒否する。単独の `unchecked(x)` は ordinary lexical call として扱う。

`loop`、`continue`、`break` は §27 の制御構文に使う。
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
これはfuture qualificationの概念例であり、この版は
§26のclosed sum constructor以外の`::` source lookupをadmitしない。

ただしqualification / importはordinary lexical lookupの機構であり、
§21.7のassociated-function ownership/candidate setを暗黙に拡張してはならない。

## 21.9 overlap / ranking（Deferred）

v0 では:

- specialization なし
- overload ranking なし
- implicit conversion-based candidate selection なし
- backtracking なし

overlapping associated generic definitions は definition-time error。

## 21.10 dependent result type（Deferred）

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

## 21.10a dependent semantic summary（Deferred）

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

## 21.11 inferred requirements（Deferred）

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

ここでは将来の generic container の設計条件を示す。現行の公開 source は §25 の固定 Array、各選択済みの core 型と操作に従う。利用者定義の generic container 操作、下記の汎用 insert・remove・drain・refund は Deferred。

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

以下の size・alignment は対象上で検証する内部量である。公開 layout query の構文・型は Deferred。

`sizeof(T)` は target-dependent compile-time `usize` であり、storable T representation が占有する bytes を返す。

`alignof(T)` は T lifetime 開始に必要な alignment を返す。

すべての storable type について:

```text
sizeof(T) >= 1
```
を保証する。

### target layout の内部証拠

compiler は、完結した実型の size・alignment・stride を target 上で確定する。固定 Array の隣接要素の stride は同じ実型の `sizeof(T)` とする。exact grant と slot 化では、その対象上の量を実 backing の範囲・整列と照合する。§3.2a の operation が公開する情報・権限は同節に従う。将来の `Layout<T>` 等の公開 witness は Deferred。

内部の layout 情報から Allocation、Storage、slot、ptr provenance 又は特定値の貸出は得られない。フィールドの offset や記憶順は公開しない。対象の storable size は正とする。zero-sized storable root は Deferred。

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
ordinary checked な scalar read は、compiler が Defined を証明できない場合に拒否する。§8.2 の局所構文は raw byte read に使えない。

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

将来 raw helper の formal／call の source を選ぶ場合、compiler は、その body が含む `storage_read_byte` の bounds、raw-read access、`RawDefined` requirement を
caller-visible internal semantic summaryとしてbody-sensitiveに伝播してよい。
callerでそのrequirementを証明できなければordinary callをrejectする。
compiler precisionを失ったことを`Defined`の証拠として扱ってはならない。

author 又は実行時契約が証明責務を引き受ける方式も、該当する公開 source が別途選択された場合は §8 と §20 の条件に従う。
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
general I/O / FFI source API自体はこの版では定義しない。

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

native array と contiguous range access を、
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

実 source の要素アクセスは §25.9 の span 経由とする。standalone の `array_element`、`array_element_ptr`、添字構文、ptr の decay はこの概念 operation から公開されない。

## 25.2a whole-value Array consuming decomposition

`consume_array` は **Deferred** とする。non-Copy の要素を持つ Array の構築（§25.2b）を選ぶ版で、一緒に選ぶ。この版で構築できる Array は Copy で、要素は §25.9 の span から `loop` で読める。この節の残りは、選ぶ時の意味条件である。

既に source で利用できる complete な `Array<T,N>` の実値に、`consume_array(array, { |item: T| … })` を適用する。T と N は第1引数の解決済み型から決まる。consumer は第2引数の inline nonescaping callable block とし、binder の明示型を実 element type と一致させ、各正常完了は `unit` を返す。§19.2–4 の規則を使う。この専用位置で inline block を選び、一般の callable 型、呼出可能値を取る新しい source、明示型引数つきの generic function 呼出し、Array の構築・受渡し形式は追加しない。lookup は §24 冒頭と同じ lexical-first とする。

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

<a id="252b-採用済みの固定-array-構築と-copy-read"></a>

## 25.2b 固定 Array の構築

公開構築の形は `Array<T,N>{e0, …}`。ここで `T` はこの位置で適格な、具体的で完結した storable・Sized・Copy 型とする。要素型の適格性と §23.1 の target size・alignment・stride を、実型と実長で確認する。入れ子の固定 Array を要素に使う場合も同じ規則を再帰的に適用し、型の完結と target layout を要する。`N` は `usize` で表現できる非負のコンパイル時要素数で、この構築では型引数に十進数字列で書く。

各初期化子は厳密な `T` 型の適格な式で、個数は `N` と一致する。記述順に一度ずつ完全評価し、対応する index の実 fixed child を初期化する。全初期化と layout 検査が成立した一つの Array 値を得る。部分初期化を公開しない。`N=0` では初期化子はなく `{}` と書く。実要素と有効な index は0、Array 自体の object size は §25.1 に従う。

完成した値は普通の local、全体の Copy、及び §18.1 の普通の非 generic 関数の値 parameter・result に使える。Copy した別の local は別配置で、その子への更新は元の Array の子を更新しない。通常の値や子が持つ依存は Copy や値の受渡しでも保つ。例えば `Array<u8,2>{u8(1), u8(2)}`、`Array<bool,0>{}`、`Array<Option<u8>,4>{e0, e1, e2, e3}` は同じ規則の例である。

要素の公開アクセスは §25.9 の実 lexical loan から得る span を使う。実 `usize` の範囲、child の identity、access mode、実 scope と依存を確認する。実 child の read や replace は §17.4、要素の match は該当する既存の規則に従い、実旧値・sibling・各到達辺の post-state を区別する。non-Copy Array の新しい公開構築と普通の関数値境界、Array の Copy 積 field（§16.4）、利用者定義 generic の新しい適格位置、§25.11 が選ばない span parameter、一般の ref parameter（§18.1a）、ref／span result は Deferred。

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
- 覆われるすべての要素の byte 範囲は同じ live BackingRegion に属する。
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

## 25.6a 要素をまとめて写す `copy_elements`

```text
copy_elements(
    dst: span<write,T>,
    src: span<read,T>
) -> unit
```

precondition は `len(dst) == len(src)` とする。成立を示せない呼出しは拒否する。長い方の一部だけを写す時は、先に `subspan` で長さをそろえる。

`T` は §25.11 の仮引数に使える要素型とし、`dst` と `src` で厳密に一致させる。`span<write,T>` の `src` は §25.8 の弱化で渡せる。`dst` に `span<read,T>` は渡せない。

- **意味。** 引数を順に一度ずつ評価した後、`src` の全要素の値を読み、その後で、同じ index の `dst` の要素へ書く。二つの範囲が重なっていても、書かれる値は、どの書込みよりも前の `src` の値である。
- **長さ0。** 何も読み書きしない。番地も使わない。
- **寿命。** 要素の寿命は変わらない。`dst` の要素は、写す前から live で初期化済みである。書込みは各要素への `store` と同じく扱い、§17.4 の条件を適用する。要素への既存の ref は、有効なまま新しい値を読む。
- **事実。** 写した後は、`dst` と重なりうる要素の現在値の事実を残さない。先に読んで束縛した値、範囲、長さの事実は変わらない。`src` の値の事実を `dst` へ移すことは要求しない。
- **効果。** `dst` の範囲全体への Change と、`src` の範囲全体の読取りとする。二つが重ならないことは導かない。

積の要素では、値として写す。写した後の `dst` の padding の内容は定めない。

名前は字句優先で解決する。

```newlang
fn append_at(to: span<write,u8>, at: usize, from: span<read,u8>) -> bool {
    let n = len(from);
    if (at <= len(to)) {
        let room = len(to) - at;
        if (n <= room) {
            copy_elements(subspan(to, at, n), from);
            true
        } else { false }
    } else { false }
}
```

`from` が `to` の一部と重なる呼出しでも、写される値は、写す前の `from` の値である。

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
型を書いた構成子 `Option<span<read,T>>::Some(…)` の中身も、この選択済みのcontextに当たる。`Option<span<write,T>>` の値を `Option<span<read,T>>` として使うことはできない。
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

`array_span` は `ref<mode, HeapArray<T>>` にも使え、全要素の `span<mode,T>` を返す。result length は持ち主の要素数。span は ref の scope と依存を継承し、write の span も持ち主を移転又は解放する権限を持たない。この ref は、`HeapArray` の local の貸出と、§17.1 の field から得る。以下の span の操作と §25.11 の受渡しは、固定 Array 由来の span と同じ規則による。

Cのarray-to-pointer decayに相当するimplicit conversionは導入しない。
Array から span への変換は、次に選ぶ明示的な typed operation とする。

- 既に source で利用できる、完成した live 固定 Array が Available な直接 lexical local にあるとき、§13.8 の `loan_read(array) { |r| … }` 又は実 write access のある `loan_write(array) { |r| … }` を使える。`array_span(r)` はこの binder の実 Array と同じ mode・長さ・scope・依存をもつ span を返す。公開構築は §25.2b、貸出 place は §13.8 に従う。
- `array_span(r)` の `r` には、上の binder のほか、選択済み関数の仮引数、又は §10.1 の `ref_from_ptr` から得た、完成した live 固定 Array 全体の実 ordinary ref を使える。
- 同じ loan body 内に、実 span を local に受けるか、`len(s)`、`element(s, i)`、`subspan(s, start, count)` の位置引数に渡せる。添字と部分範囲は `usize` 値と実際の bounds の証明で決める。§25.6–8 の mode と scope を保存する。長さゼロの span も元の lexical scope を越えない。
- `element` が返した実 child ref に対する公開操作は §17.4 に従う。各操作は scope と実 mode を保ち、独立した element lifetime を始めたり終えたりしない。
- 各 call は §24 冒頭の lexical-first lookup に従う。ユーザー関数の同じ綴りや同じ数値が、実 span 由来の mode、bounds 又は actual child の証拠になることはない。ref／span とそれに依存する値・状態は body 終了前に §13.8 の scope 検査を受ける。span の formal は §25.11 が選ぶものに限る。span を返す function result の source、custom backing、暗黙の貸出や `unchecked` の新形式は追加しない。

## 25.10 dynamic container / custom backing bridge

§3.2c の `HeapArray` を除き、動的な claim や custom backing からの span materialization は **Deferred** とする。
固定 Array と `HeapArray` 由来の span は §25.9 に従う。metadata だけから span の access や stability を得ることはできない（§15）。

## 25.11 scope / function boundary

span は ordinary ref と同様に scope-bound / nonescaping である。次は capability の意味条件であり、v0 で選ぶ source 位置は §25.9 と本節の「普通の関数の仮引数」に従う。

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

### 普通の関数の仮引数

普通の非 generic 関数の仮引数の型に、`span<read,T>`、`span<write,T>`、`Option<span<read,T>>`、`Option<span<write,T>>` を使える。この位置の `T` は、§25.2b の要素型のうち、数値型、`bool`、`byte` と、それらだけから成る積及び固定 Array とする。

- **渡せる値。** 実引数は、生きた貸出又は仮引数から §§25.7–25.9 に従って得た実 span、又は §31.1 の入口が作る span とする。要素型は厳密に一致させる。`write` の実引数は `read` の仮引数に §25.8 の弱化で渡せる。逆は拒否する。長さ0の span も渡せる。固定 Array からの暗黙の変換はない。
- **`Option`。** `Option<span<mode,T>>` の値は、実引数の位置で `None` 又は `Some(実 span)` から構築するか、同じ型の仮引数をそのまま渡して与える。§31.1 の入口も、この値を作れる。仮引数は §26 の exhaustive な by-value `match` で使う。`None` と、長さ0の span を持つ `Some` は別の値である。target のアドレス表現が空であることだけで両者を同一視してはならない。
- **寿命。** 実引数の span は、元の貸出の scope と §13.5a の依存をすべて保って渡る。`subspan`、`Option` の構築と `match`、次の関数への受渡しでも失わない。span と `Option` の値を、結果、field、その他の保存位置、呼出しより長い scope へ出せない。span の仮引数を得ても、元の Array や root の寿命を終える権限は生じない。
- **束縛。** span と `Option<span<mode,T>>` の束縛は、`loan_read`／`loan_write` の対象にしない。仮引数が表す範囲と長さは、その束縛の scope の間変わらない。`if`、`match`、`loop` の結果や `loop` parameter として、span を選び又は運ぶ形はここで選ばない。
- **本体の検査。** 実引数の長さを仮定しない。`len(s)` は、呼出しの間変わらない未知の `usize` とする。§25.6–7 の範囲の条件は、本体が確かめた事実から証明する。caller だけが確かめた条件は使えない。
- **重なり。** 仮引数どうし、及び仮引数の span と他の ref が同じ要素を指さないことを仮定しない。型の上で重なりうる要素への書込みの後は、どの仮引数から見た現在値の事実も残さない。先に読んで束縛した値、範囲、長さは変わらない。actual の対応を当てはめる検査をこれに代えるときは、関数の中からの呼出しと `Option` を通した呼出しを含むすべての呼出しで行い、呼出しで確かめるまで重なりが無いものとして受理しない。`span<write,T>` は排他ではなく、`noalias` を導かない。
- **呼出しの後。** `span<write,T>` を渡した呼出しは、範囲全体への Change とする（§25.12）。caller は、重なりうる要素の現在値の事実を、どの束縛から見たものも残さない。関数が他の仮引数を通して起こす Change、Reset、EndRoot、Unknown も、範囲の依存を持つ値に対して §§13.5b、17.4、26.17–18 の競合条件で照合する。
- **直和の payload。** 直和の payload 又はその内側にある固定 Array から得た span は渡せない。関数が受け取った ref から span を作る場合は、呼出しごとに実際の元で判定する。

代表例:

```newlang
fn find(s: span<read,u8>, x: u8) -> bool {
    loop (i = usize(0)) {
        if (i < len(s)) {
            if (read(element(s, i)) == x) { return true; } else { continue(i + usize(1)); }
        } else { return false; }
    }
}

fn find_or(s: Option<span<read,u8>>, x: u8, missing: bool) -> bool {
    match s {
        None => { missing },
        Some(present) => { find(present, x) },
    }
}
```

`find_or(Option<span<read,u8>>::None, u8(1), true)` は `true` を返す。長さ0の span を `Some` で渡した場合は `false` を返す。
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

payload 型には、値として既に選択された concrete scalar、完成した referent を指す既に適格な `ptr<T>`、完成した積、既知の concrete sum、または `Allocation`、`Storage`、`LifetimeDomain` の既存の concrete authority を使える。§3.2c の `HeapArray<T>` も使え、それを運ぶ直和の位置は §26.26a による。本節で宣言する別の具体 sum も、同じ unit で完結できる payload 型として参照できる。payload は target 上で整合する layout を持つ complete storable type とする。複数の値を一つの variant に直接宣言する形式は設けず、既存の積を一つの payload として使う。型が source で表せることは構成時に実値や権限を得た証明にはならない。将来の visibility の余地は §28.6 を保ち、§16.4 の積の member 適格性や既存の専用キャリアの発行・利用制限には各節を適用する。

名前の登録と衝突は shared lexical unit の規則に従う。型の宣言 identity を集めて payload 型を解決し、値として内包する依存が有限かつ非循環であることを確認する。既に別の規則で許された ptr を通じた参照は値の内包とは区別する。payload 宣言そのものを理由に、不完全型又はこの宣言から循環参照する新しい型への ptr を適格化することはできない。§16.3 などが既に選んだ再帰の例外は、それぞれの範囲内で適用する。型が未解決、不完全又は by-value cycle に入る場合は、未使用の宣言でも拒否する。型と layout を完結させた後、署名と本体を検査する。登録・完結に失敗した unit は不完全な nominal identity、署名又は source-issued value を公開しない。異なる名義型は variant 名、payload 型、layout が同じでも別の型である。

### 通常の source で使う位置

§26.3 の qualified constructor で payloadless variant 又は実 payload を一つ持つ variant を構築し、ordinary local に受け取れる。これらの具体 sum は、§18.1 の ordinary non-generic direct function で by-value の parameter と result に使える。定義は独立に検査し、各 actual を正しい型の formal に対応づけ、通常の value-use と全退出の責務を確認する。通常の値渡しでは Copy 又は whole consume を適用する。結果は実際に返された whole value とその依存であり、callee-local scope の capability や失われた権限を持ち越せない。新しい sum の承認により別の閉じた profile にあるより広いリレー、再帰呼出しや source-issued authority の新設を許可することはない。

ordinary local の current live sum は、この節の source 経路で §13.8 の direct local `loan_read`／`loan_write` により借りられる。§26.9–16 を適用し、値による match と、明示的な current ref の borrowed match を使える。borrowed match は実 parent の現在の variant を読むアクセスと、実 occurrence に必要な mode・scope を確認する。選んだ arm と payload の関連はその実 parent に結び付き、match で別の場所を借りたり親の lifetime を延ばしたりしない。入れ子の borrowed match は §26.27 に従って実際に通過した各 occurrence への依存を保つ。Copy した sum から作る新しい place の occurrence は、その Copy 元の借用 capability と区別する。

### payload の読取り・置換と責務

この節で宣言する sum の borrowed match から得た、current な payload occurrence の ordinary ref に対する公開操作は §17.4 に従う。payload の型と実 occurrence が同じままの更新ではその occurrence を維持する。親 sum の実 write ref に対する `replace(parent, new_sum)` は §26.7 の whole 更新である。親 root は保つが、旧 occurrence は同じ variant への更新でも終了する。以前の payload token は新しい occurrence の証拠にならない。両方の置換とも、返された旧値を通常の Copy／Discardable と各出口の規則で処理する。

core call の解決と適格性は §17.4 に従う。依存する payload capability が live の間、同じ occurrence を終了し得る alias 書込み・whole 更新を拒否する。借用 match の `Variant(_)` と payloadless arm 自体は payload capability を作らないため、これらの場合も他の live dependency を実際に調べて親の操作を判定する。

この節のすべての match は §26.11 の exhaustive 判定に従う。payload が non-Discardable なら `Variant(_)` による値の破棄は成立せず、受け取った実値を消費、移転又は明示して返す。payload の無い variant を構築した場合でも、sum 全体の Copy／Discardable は §26.4 の型特性である。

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

§16.3 の自己 pointer に対する `Option<ptr<Self>>` は、同じ concrete nominal Option の例である。構築・match・Copy に以下の普通の規則を用いる。

§3.2a の typed allocation は §3.2a の core nominal type を payload に持つ concrete `Option<OneBacking>` を返す。その既知の instantiation は §26.9–13 で扱う。

`Option<span<mode,T>>` は §25.11 の仮引数と、その実引数の位置に限って使える。payload の span は元の scope と依存を保ち、`Option` に入れても保存できる値にはならない。

payload が §26.26a の持ち主の値である `Option` は、同節の位置に限って使える。

## 26.3 construction

constructorはnominal value constructionでありordinary function lookup / associated-function lookup / member lookupには参加しない。

semantic context で既知の closed nominal sum に対する constructor の公開形式を次に示す。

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

公開形式を次に示す。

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

公開 pattern の形式を次に示す。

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

## 26.14a 借りた直和を受ける普通の関数

普通の非 generic 関数の仮引数の型に、`ref<read,S>` と `ref<write,S>` を使える。`S` は、Copy な具体的な直和（§26.1）と、Copy な `Option<T>`、`Result<T,E>` とする。payload は、数値型、`bool`、`byte`、それらだけから成る Copy の積、同じ条件の直和とする。

- **使える操作。** 仮引数に対して、borrowed match（§26.14–17）、`read`、`replace`、`store`、`swap`（§17.4）、同じ型の仮引数を持つ次の関数への受渡しを使える。mode は §§11.4、26.14 に従う。`read` の仮引数から、payload への `write` の ref は得られない。
- **渡せる ref。** 直和を持つ ordinary local の貸出し、固定 Array や範囲の要素（§25.6）、直和の payload、同じ型の仮引数から得た、実 ordinary ref とする。
- **本体の検査。** 入口で、どの variant も仮定しない。
- **重なり。** 仮引数どうし、payload の ref と親の ref、二つの要素の ref が、同じ場所を指さないことを仮定しない。型が違っても、一方が他方の payload の中を指しうる時は、重なりうるとして扱う。
  - payload の ref が live な間に、重なりうる親の全体を `replace`、`store`、`swap` で替える形は、§26.17 により拒否する。live かどうかは §13.5a に従い、compiler は、最後に使った後でも、ref の束縛の scope である腕の終わりまで live と扱ってよい。
  - 重なりうる ref から書いた後は、ほかの ref から読む値と、どの variant かについて、書く前の事実を使わない。payload から payload へ書く時も同じとする。
  - 関数の中だけでは決まらない時は、すべての呼出しで、実際の対応を当てはめて確かめる（§§13.5b、26.18）。同じ場所か違う場所かが分からない時は、同じ場合と違う場合の両方で本体が安全だと示せなければ、その呼出しを拒否する。
- **呼出しの後。** `write` で渡した直和は、関数が起こしうる変更をすべて反映する。どの variant かと、payload の値の事実は、関数が変えないと示せる時だけ残る。

結果として ref を返すことと、呼出しより長い保存は、§18.5 のとおりできない。

次には、この節を適用しない。いずれも **Deferred** とし、別の節が選ぶ形はその節に従う。

- 持ち主を運ぶ直和など、non-Copy の直和。`HeapArray` を運ぶ直和は §26.26a、旧値を返す保管先は §18.1c に従う。
- 範囲又は ref を運ぶ直和。`span` を運ぶ `Option` の値の受渡しは §25.11 に従う。
- `ptr<T>` を運ぶ直和と、固定 Array を運ぶ直和。
- generic 関数の仮引数と、`export(c)`、`extern(c)` の境目での直和の ref。

```newlang
fn take_down(slot: ref<write,Option<u8>>) -> u8 {
    match slot {
        None => { u8(0) },
        Some(v) => {
            let old = read(v);
            store(v, u8(9));
            old
        },
    }
}

fn main() -> unit {
    let slot = Option<u8>::Some(u8(3));
    let old = loan_write(slot) { |w| take_down(w) };
    assert(old == u8(3))
}
```

次は拒否する。`g` が `slot` と同じ場所を指す呼出しでは、`store` が `v` の指す payload を終わらせるためである。

```text
fn bad(slot: ref<write,Option<u8>>, g: ref<write,Option<u8>>) -> u8 {
    match slot {
        None => { u8(0) },
        Some(v) => { store(g, Option<u8>::None); read(v) },
    }
}

loan_write(a) { |w| bad(w, w) }
```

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

## 26.26a 持ち主を運ぶ直和

**直和の値は、現在の variant の payload が持つ責務を、そのまま運ぶ。** 直和に入れても、移しても、取り出しても、責務は増えず、減らず、別の持ち主の責務に変わらない。payload の無い variant と、持ち主を含まない payload の variant は、責務を運ばない。

この節の「持ち主の値」は、`HeapArray<T>` と、`HeapArray<T>` だけを責務として持つ完成した積（§16.3.7。入れ子の深さで決めない）である。この節の規則は、持ち主の値を payload に持つ `Option` と、§26.1 の利用者の直和に適用する。

使える位置は、ordinary local、普通の非 generic 関数の by-value parameter と result、by-value の `match` の対象、`if` と `match` の結果、`loop` の `break` の値、`return` の値とする。

次は、上の一文と既存の規則から導かれる。

- **構築。** payload の式の持ち主を消費し、直和の値が、その責務を持つ唯一の値になる（§§4.7、26.3）。
- **捨てられない。** Copy と Discardable は、型だけで決まる（§26.4）。持ち主を運ばない variant だと分かっていても、直和の値は、消費するか、移すか、返す。
- **取出し。** by-value の `match` は直和の値を消費し、選んだ腕の束縛だけが責務を持つ（§§26.12、26.26）。ほかの腕に責務は生じない。持ち主の payload を `Variant(_)` で捨てることはできない（§26.13）。
- **合流。** `if` と `match` の結果は、実際に通った辺の値とその責務を一つ運ぶ（§§26.24、27.3–4）。辺ごとに別の持ち主を返してよい。外側の持ち主の可用性は、すべての正常な辺で一致させる（§26.25）。
- **早い `return`。** 直和の値は関数の結果へ移る。残るほかの持ち主は、その出口までに処理する（§27.9）。
- **事実。** 移転は payload の値を変えないので、`HeapArray` の長さと要素の事実は、現在の variant が分かる範囲で保たれる。合流の後に使えるのは、すべての辺で成り立つ事実だけである。

したがって、関数が失敗した後の持ち主は、署名の型から読める。

| 契約 | 成功した時の持ち主 | 失敗した時の持ち主 | 形 |
| --- | --- | --- | --- |
| いつも消費する | 呼ばれた側 | 呼ばれた側 | 値の仮引数。結果に持ち主が無い |
| 成功した時だけ消費する | 呼ばれた側 | 呼んだ側 | 値の仮引数。失敗の variant の payload に持ち主がある |
| 新しい持ち主を返す | 呼んだ側 | 無い | `Option<持ち主の値>`、又は失敗の variant に持ち主が無い直和 |
| 借りるだけ | 呼んだ側 | 呼んだ側 | `ref` 又は `span` の仮引数 |

型が示すのは、呼出しの後に、だれが責務を持つかである。返された持ち主が、渡したものと同じ領域であることは、型からは分からない。

### この版で選ばないもの

この節の直和の、貸出しと borrowed match、参照越しの `replace`・`store`・`swap`、field への保存、loop parameter、固定 Array の要素、generic の実引数、ほかの直和の payload にすること、`Result` に持ち主を入れること、`HeapArray` と `Allocation`・`Storage`・`LifetimeDomain` を一緒に持つ積を payload にすること、持ち主の値を運ぶ直和の別の variant にそれらの権限を持たせることは **Deferred** とする。

### 例

```newlang
struct Unsent { data: HeapArray<u8>, code: i32 }
sum Sent { Done(usize), Refused(Unsent), }

fn send(d: HeapArray<u8>, ready: bool) -> Sent {
    if (ready) {
        let n = loan_read(d) { |r| len(array_span(r)) };
        release_heap(d);
        Sent::Done(n)
    } else {
        Sent::Refused(Unsent { data: d, code: i32(11) })
    }
}

fn send_or_drop(d: HeapArray<u8>, ready: bool) -> bool {
    match send(d, ready) {
        Done(n) => { true },
        Refused(u) => {
            let Unsent { data, code } = u;
            release_heap(data);
            false
        },
    }
}
```

`release_heap(data)` を書かなければ、`Refused` の腕の出口に `data` が Available のまま残るので拒否される。`Done` の腕で `d` を解放することも、`d` が Consumed なので拒否される。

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

ordinary binding は single-assignment、value flow、non-Copy availability analysis に従う。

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

binding name は普通の字句名であり、§21.8 の distinguished core 綴りと構造語を使用できない。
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
- receiver 名に §21.8 の distinguished core 綴りと構造語を使用できない。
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

公開形式を次に示す。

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

condition expression は一度評価し、厳密な core `bool` を要求する。条件に §7.4 の論理式を使う場合は、その公開構文と短絡の規則を適用する。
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
future `else if` sugarを追加する可能性はDeferredであり、この版ではsyntax identity / flattening ruleを固定しない。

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

`if` の固有構文には `if let` / pattern condition / match guard / ternary conditional を含めない。

## 27.5 loop expression

loop は loop-carried state を parameter values として明示する value-producing control construct である。

公開形式を次に示す。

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
- `parameter_name` に §21.8 の distinguished core 綴りと構造語を使用できない。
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

各 later iteration では continue edge から fresh bindings を導入する。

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

> この loop parameter の slot が現在運んでいる affine package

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

header abstraction は無限に続き得る concrete package ID の列を列挙する必要はないが:

- static type equalityからidentity equalityを推論しない
- possible originが複数でもaffine responsibilityをduplicateしない
- identity correlationを失って安全性を証明できない場合はprecision rejectしてよい

ものとする。

### static reachability basis

本節で `reachable continue / break / return edge` とは、
ordinary static control-flow semanticsで不可能と証明されていないedgeをいう。

host fixture / test harness / incidental runtime-known condition valueだけを理由にedgeを削除してはならない。

既存static semanticsがあるedgeへnormal controlが到達しないことを証明する場合はそのedgeを除外してよい。
この版はgeneral constant propagation / symbolic executionを要求しない。

### nested loop / body-sensitive call composition

nested loopは各自のheader state `H` を持つ。

- inner continueはinner headerだけへ戻る
- inner breakはinner loopのnormal result/post-stateとしてouter iterationへ戻る
- inner returnはenclosing function exitへ流れる
- outer continueはinner loopからnormalに戻ったpost-stateを通常どおりouter header transferへ用いる

nested fixed pointがimplementation上必要でも、それは新しいlanguage semantic categoryではない。
この版では、一つの active loop が含む普通の制御・状態操作を公開実装の下限に含める。nested-loop production は Deferred。

known acyclic body-sensitive callはcurrent iteration内の通常のstate transferとして扱う。
calleeのcaller-visible post-state / dependencyはcontinue / break / return edgeへそのまま流れる。
repeated executionはloop headerのcyclic abstractionが要約してよく、literal infinite inliningを要求しない。

循環する関数の呼出しの解析の下限は §34.8 に従う。

## 27.6 continue

公開 item の形式を次に示す。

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

公開 item の形式を次に示す。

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
- conditional non-Copy break identityのlanguage legalityは維持し、production representation不足をsource restrictionにしない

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

公開 source では、normal fall-throughを避けるterminatorは§19.1のdedicated `continue_item` / `break_item` / `return_item`等として明示する。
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

### 普通の実行 entry

実行する unit の入口は、unit 内で一意に解決する普通の非 generic 宣言 `fn main() -> unit` とする。普通の呼出しと同じ型・本体・各退出を検査する。正常完了で unit を返す。その他の型・引数形を入口にしない。入口のない unit も型・定義を検査できる。定義の検査と実行可能成果物の発行は別の判定とする。C のプログラムに組み込む成果物は §31.1 に従い、`main` を要しない。

## 28.2 single lexical namespace

**Provisional**

v0ではtop-level ordinary declarationsを一つのlexical namespaceで扱う。

ordinary declaration lookupはこのsingle compilation unit内で完結する。

異なるphysical source fileに分かれていても同じnamespaceに属する。

§18.1 ordinary non-generic function declaration については、
同じsemantic compilation unit内のfunction name/signature visibilityをdeclaration textual orderから独立とする。
function bodyのordinary function name resolution / definition-time checkingより前に、
そのunitに属する§18.1 に適格な ordinary function signaturesがsemanticにavailableでなければならない。
これは全future declaration categoryへorder-independent visibilityを一般化するruleではなく、
§18.1で閉じたordinary function declaration categoryのexact ruleである。

§16.3 の自己 header は、フィールド解決より前に同じ意味単位で集める。その時点で参照できる範囲は §16.3 の条件による。

§16.4 の普通の積の宣言と使う具象型は、単位全体から集める。このカテゴリでは、フィールド型の解決と型の完結を、普通の署名・本体の検査の前に行う。他の宣言カテゴリにはそれぞれの規則を適用する。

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

<a id="draft-1722-future-private-representation-no-foreclosure"></a>

### 将来の private representation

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

将来、呼出し先の本体を渡さずに §34 の下限を満たす方式を選ぶ場合は、判定に使う実引数と別名の前提、対象・種類・範囲を網羅した途中の効果、各退出での結果の値・来歴・責務と呼出し後の状態を、検査済みの情報として表せなければならない。

その情報に書かれていないことを「無い」と結論できるのは、問う対象、種類、範囲、経路を、その情報が網羅すると示されている場合だけとする。それ以外は不明とする。§13.5b の空集合が示すのは、同節の種類の効果が無いことだけである。各結論が頼る引受け（§§8.2、8.4、31.1、31.2）は、呼ぶ側と呼ばれる側のどちらから届くものも含めて、compiler が証明した事実と区別して表す。

実装の差替えで既存の証明を再利用するには、同じ実引数・別名条件で新しい前提を満たし、呼出し側が依存した効果の制約と各退出の保証が、新しい検査済みの情報からも従うことを確かめる。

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

実装は、循環する呼出しの深さに上限を置いてよい。上限を超える呼出しは、本体を始めずに診断 trap で停止する。上限と数え方は、実装が定めて示す。

### スタック領域の枯渇

スタック領域の枯渇は、プログラムの異常終了を引き起こしてよい。ただし、スタック領域の枯渇によってメモリ安全性が損なわれてはならない。実装は、この要件を静的証明、動的検査、実行環境による保護、またはこれらの組合せによって満たしてよい。

スタックに割り当てられた領域を越えて、ほかのメモリを破壊してはならない。領域が足りない時は、破壊の前に停止する。又は、枯渇が起きないことを前もって示す。この停止は診断を伴わなくてよい。上の段落の上限による停止は診断 trap とし、それを置くだけでは、この要件の全体を満たしたことにならない。

実装は、用いる方法と、それが成り立つ環境の条件を示す。枯渇せずに実行を完遂できることと、再帰が終わることは、この要件に含まない。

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
- §31.1 の C の側の約束に反する呼出し
- §31.2 の宣言の作者の約束に反する宣言を通した呼出し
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
§31.1 の入口と §31.2 の宣言を除き、normative FFI surface自体は§34のとおりDeferredである。

## 31.1 C から Pank を呼ぶ入口

普通の非 generic 関数の宣言に `export(c)` を付けると、同じプログラムの C のコードから、その関数を C の関数として呼べる。

```text
exported_function_decl :=
    'export' '(' 'c' ')' 'fn' function_name '(' [export_parameter (',' export_parameter)*] ')'
        '->' result_type lexical_block

export_parameter :=
    ['nonnull'] ['cstr'] parameter_name ':' parameter_type
```

`export` は宣言の先頭で直後に `(` が続く時だけ、`nonnull` と `cstr` は仮引数の名前の前に置かれた時だけ、この意味を持つ。どれも名前として予約しない。直後に `:` が来る綴りは、仮引数の名前である。

Pank の中からは、`export(c)` の無い関数と同じように呼べる。印と、以下の境目の確認は、Pank の中の呼出しには関係しない。

### C の形

C の関数名は、Pank の関数名と同じ綴りとする。C の仮引数は、Pank の仮引数の順に、次の表のとおり並べる。C の仮引数の名前は Pank と同じとし、`span` の個数には、その名前に `_len` を付ける。C の形は宣言の名前、仮引数の名前、型と印、結果の型だけで決まり、本体には依存しない。

| Pank の仮引数 | C の仮引数 | 入口で `NULL` が来た時 |
| --- | --- | --- |
| `x: V` | `V` に対応する C の型の値1つ | — |
| `x: Option<V>` | `const V *` | `None`。`NULL` でなければ、入口で1回読んだ値の `Some` |
| `nonnull r: ref<read,V>` | `const V *` | 停止 |
| `nonnull r: ref<write,V>` | `V *` | 停止 |
| `nonnull r: ref<read,Array<V,N>>` | `const V *`。先頭の要素を指す | 停止 |
| `nonnull r: ref<write,Array<V,N>>` | `V *`。先頭の要素を指す | 停止 |
| `nonnull r: ref<read,T>`（`T` は §31.2 の C の型） | `const T *` | 停止 |
| `nonnull r: ref<write,T>`（同じ） | `T *` | 停止 |
| `s: Option<span<read,V>>` | `const V *`、`size_t` の2つ | 長さによらず `None` |
| `s: Option<span<write,V>>` | `V *`、`size_t` の2つ | 長さによらず `None` |
| `nonnull s: span<read,V>` | `const V *`、`size_t` の2つ | 停止。長さが0でも同じ |
| `nonnull s: span<write,V>` | `V *`、`size_t` の2つ | 停止。長さが0でも同じ |
| `cstr s: Option<span<read,u8>>` | `const char *` | `None` |
| `nonnull cstr s: span<read,u8>` | `const char *` | 停止 |

`V` は、固定幅の数値型、`usize`、`bool`、`byte` のどれかとする。C の型は、`iN` が `intN_t`、`uN` と `mN` が `uintN_t`、`usize` が `size_t`、`bool` が `bool`、`byte` が `uint8_t` である。`N` は1以上とする。

結果の型は `V` 又は `unit` とする。`unit` は C の `void` になる。

表の `ref<mode,V>` と `ref<mode,Array<V,N>>` は、`export(c)` の無い普通の非 generic 関数の仮引数にも使える。

表に無い型と印の組合せは、宣言の位置で拒否する。特に、印の無い `ref<…>` と `span<…>` は拒否する。ポインタが `NULL` でないことは、作者が `nonnull` と書いた時だけ前提になる。

### 範囲の値

- **長さ。** `size_t` の引数は、バイト数ではなく要素の個数である。`span` の `len` はこの個数になる。
- **長さ0。** `NULL` でない番地と0の組は、長さ0の `span` になる。`Option` では `Some` であり、`None` とは別の値である。この番地の先は読み書きしない。
- **C の文字列。** `cstr` は、最初の値0の `char` の手前までを `span` とする。長さに終わりの0を含めない。先頭が0なら長さ0の `span` になる。`NULL` かどうかを、文字を読む前に決める。

### 境目の確認

次のどれかが成り立つ呼出しは、診断 trap で停止する。停止する時は、本体を始めず、引数の指す領域に何も書かない。

1. `nonnull` の引数が `NULL` である。
2. `NULL` でない範囲の大きさ（個数と要素の大きさの、数学上の積）が、target の `PTRDIFF_MAX` を超える。
3. `NULL` でない範囲の先頭の番地に大きさを足すと、target の番地の上限を超える。
4. 二つの引数の範囲が1バイト以上重なり、少なくとも一方が `write` である。ただし、両方が同じ要素型の `span` である時を除く。
5. 長さ0でない範囲の先頭の番地が、要素の型の、target の alignment に合わない。

どれも、桁あふれで結果が変わらないように判定する。2、3、5 は、`Option<V>` の `NULL` でない引数にも、`V` 一つの範囲として適用する。

4 の範囲は、`span` と `cstr` ではその全要素、`ref` では指す値の全体とする。長さ0の範囲は何とも重ならず、端が接するだけの二つの範囲も重ならない。`None` になる引数は範囲を持たない。`Option<V>` の引数は、確認の後、本体の前に値を読み終えるので、4 の対象にしない。C の型の ref は大きさが分からないので、2、3、5 の対象にせず、4 では先頭の番地の1バイトを範囲とする。残りの重なりは約束の7による。除いた組、つまり同じ要素型の二つの `span` は重なってよく、§25.11 の規則に従う。

1〜5 に当たる呼出しは、生成されたヘッダの宣言を通していれば、次の「C の側の約束」に反していても停止する。`cstr` の終わりを探す読取りが約束の2に反する時だけを除く。

診断は、関数、引数、上のどの番号かを示す。二つ以上が成り立つ時に、どれを示すかは定めない。

この確認は §8.4 の `assert` ではなく、`contracts=assume` でも省略しない。生成物は、この確認が不要であると C コンパイラに伝える宣言を、同じ引数に付けてはならない。

### C の側の約束

次は境目で確かめられない。呼ぶ側の C がすべて守る。

1. 範囲の全体が、要素の型で読める、生きた、初期化済みの領域である。`ref<write,…>` の指す先と `write` の範囲も、本体が先に書く場合を含めて初期化済みで、書込みもできる。`bool` の要素は0か1である。`Option<V>` の `NULL` でない引数でも同じとする。
2. `cstr` の引数は、終わりの0まで読める。
3. 呼出しの間、ほかのスレッドや signal handler が、その領域を解放せず、書き換えない。`write` の領域は、読みもしない。この関数から呼ばれる C の関数も、その領域を引数として渡された時を除いて、同じとする。
4. 同じ記憶を、別の番地の二つの引数として渡さない。
5. 生成されたヘッダの宣言を通し、その仮引数の型のポインタで呼ぶ。型の違うポインタの警告を、キャストで消さない。ただし、`char`、`signed char`、`unsigned char` の並びを、`uint8_t` 又は `int8_t` の範囲へキャストして渡すのはよい。
6. 呼出しが戻る前に、`longjmp` や、スレッドの取消しなどで、その実行を打ち切らない。signal handler から打ち切ることも同じとする。プログラム全体の終了は、ここに含めない。
7. C の型の引数は、呼出しの間ずっと生きた object を指す。`write` の C の型の引数を通して、C の関数が解放し又は書き換えうる領域は、ほかのどの引数の範囲とも、ほかの C の型の引数が指す object とも重ならない。`write` の範囲は、C の型の引数を通して C の関数が読みうる領域と重ならない。

約束に反する呼出しは未定義動作とし、Pank の保証に含めない。約束を守った呼出しについては、普通の Pank の関数と同じ保証が成り立つ。§20.4 の普通の関数の責任は、この入口でも変わらない。`export(c)` の関数は、上の約束のほかに、呼ぶ側だけが知る条件を前提にできない。

### 本体から見た引数

境目から得た `ref` と `span` は、呼出しの間だけ有効な借りた範囲である。持ち主、`BackingRegion` の権利、解放の責務は渡らない。§§11、25.11 の、結果や保存位置へ出せない規則がそのまま適用される。

`export(c)` の関数は、Pank の中に呼出しが無くても、境目の確認を通るすべての引数について検査する。`cstr` の範囲に値0の要素が無いことは、本体の検査に使わない。ある呼出し元の事実を使わなければ成り立たない本体や、許される重なりのどれかで成り立たない本体は拒否する。

### 名前と生成物

`export(c)` の関数を一つ以上持つ unit から、C のプログラムに組み込む成果物と、そのヘッダを作れる。この成果物に `main` は要らない。`main` があれば普通の関数として検査するが、プログラムの入口にはせず、外から呼べる名前にもしない。`export(c)` の関数が無い unit から、この成果物を作ることは拒否する。

この成果物で、外から見える名前は `export(c)` の関数だけとする。次の名前の関数に `export(c)` を付けることは拒否する。

- `main`
- C17 又は C23 の予約語
- `_` で始まる名前と、`nl_` で始まる名前
- C17 の標準ライブラリが定める関数、object、型、macro の名前

仮引数の名前が C17 若しくは C23 の予約語又は C17 の標準ライブラリの型若しくは macro の名前である宣言、及び、`_len` を付けた名前が別の仮引数と重なる宣言も拒否する。

それ以外の C の関数やほかのライブラリとの名前の重なりは、作者が避ける。ヘッダにも、対象の環境の関数と同じ名前を避けることを示す。

ヘッダは、関数ごとに、C の宣言、引数と Pank の仮引数の対応、`NULL` の扱い、境目で確かめること、C の側の約束を示す。`write` の引数には、指す先が呼出しの前に初期化済みであることも示す。その関数から、Pank の関数を通して届くものを含めて、呼ばれうる `extern(c)` の関数の名前もすべて示す。約束の3と7は、この一覧の関数が、呼出しの中でほかの関数や入口を通して行うことも含めて守る。

別々に作った成果物は、それぞれ別の unit であり、互いを C のコードとして扱う。

### この版で選ばないもの

積、直和、`HeapArray`、`ptr`、§25.11 が許すほかの要素型、入れ子の固定 Array、`NULL` のありうる `ref<write,…>`、`Option` の結果、Pank の名前と異なる C の名前、C 以外の言語の入口は **Deferred** とする。

### 例

```newlang
export(c) fn cfg_value_kind(cstr value: Option<span<read,u8>>) -> u8 {
    match value {
        None => { u8(0) },
        Some(text) => { if (len(text) == usize(0)) { u8(1) } else { u8(2) } },
    }
}

export(c) fn cfg_find(nonnull text: span<read,u8>, x: u8, nonnull out: ref<write,usize>) -> bool {
    store(out, usize(0));
    loop (i = usize(0)) {
        if (i < len(text)) {
            if (read(element(text, i)) == x) { store(out, i); return true; } else { continue(i + usize(1)); }
        } else { return false; }
    }
}
```

```c
uint8_t cfg_value_kind(const char *value);
bool cfg_find(const uint8_t *text, size_t text_len, uint8_t x, size_t *out);
```

`cfg_value_kind(NULL)` は0、`cfg_value_kind("")` は1を返す。`cfg_find(NULL, 0, 1, &n)` は停止する。`out` が `text` の範囲の中を指す呼出しも停止する。

## 31.2 Pank から C の関数を呼ぶ宣言

C の関数と C の型を、本体と中身の無い宣言で unit に導入する。呼出しは、普通の関数の呼出しと同じ形で書く。

```text
extern_c_type_decl :=
    'extern' '(' 'c' [',' c_type_spelling] ')' 'type' type_name ';'

extern_c_function_decl :=
    'unchecked' 'extern' '(' 'c' [',' c_identifier] ')' 'fn' function_name '(' [extern_parameter (',' extern_parameter)*] ')'
        '->' result_type ';'

extern_parameter := parameter_name ':' parameter_type

c_type_spelling := [ 'struct' | 'union' ] c_identifier
```

`extern` は宣言の先頭又は `unchecked` の直後で、直後に `(` が続く時だけ、`type` は `extern(…)` の直後だけで、この意味を持つ。どちらも名前として予約しない。`unchecked` は、下の「宣言の作者の約束」を作者が引き受けた印であり、省略できない。

### 中身を見ない C の型

`extern(c) type T;` は、大きさ、並び、alignment、中身が Pank に知られていない名義型 `T` を導入する。C の側の綴りは、下の「C の側の綴り」で決まる。

`T` を使えるのは、`ref<read,T>` 又は `ref<write,T>` としての次の仮引数だけである。

- `export(c)` の関数の、`nonnull` を付けた仮引数。C の仮引数は `const T *` 又は `T *` である。
- `extern(c)` の関数の仮引数。
- 普通の非 generic 関数の仮引数。

`T` の値、local、field、要素、結果、`Option`、generic の引数は作れない。`T` の ref に使えるのは、これらの関数へ渡すことと、`write` を `read` に弱めることだけとする。`read`、`store`、`replace`、`swap`、貸出し、field の選択、`ptr` を得る操作は拒否する。違う名前の C の型は、C の側で同じ型でも、別の型である。

### C の側の綴り

`extern(c)` の C の側の綴りは、Pank の名前と同じである。型では `typedef` の名前とする。`extern(c, 綴り)` は、C の側の綴りを別に決める。Pank の unit に入る名前は、`fn` 又は `type` の後の名前だけで、綴りは名前として導入しない。したがって `extern(c, read) fn c_read` は、組込みの `read` を隠さない。

綴りは C の識別子一つとし、型ではその前に `struct` 又は `union` を置ける。C17 又は C23 の予約語、`main`、`nl_` で始まる名前、同じ unit の `export(c)` の関数の名前は拒否する。綴りは宣言の引数にすぎず、式や任意の C の文を書く場所ではない。同じ C の関数を、違う名前と仮引数で二度宣言してよい。作者の約束は、それぞれの宣言について引き受ける。

§31.1 のヘッダの一覧には、Pank の名前でなく C の側の綴りを示す。

### 関数の宣言

| Pank の仮引数 | C へ渡す値 |
| --- | --- |
| `x: V` | 対応する C の型の値1つ |
| `r: ref<read,V>`、`r: ref<read,T>` | `const` の付いた、`NULL` でないポインタ |
| `r: ref<write,V>`、`r: ref<write,T>` | `const` の無い、`NULL` でないポインタ |
| `r: ref<mode,Array<V,N>>` | 先頭の要素を指すポインタ |
| `s: span<mode,V>` | 先頭の要素を指すポインタと、要素の個数（`size_t`）の2つ |
| `s: Option<span<mode,V>>` | 同じ2つ。`None` は `NULL` と0 |

`V` と `N`、C の型との対応は §31.1 と同じである。結果の型は `V` 又は `unit` とする。表に無い形、本体、generic の仮引数、`export(c)` との併用、`nonnull` と `cstr` の印は拒否する。

長さ0の `span` は、`NULL` でない、`V` の alignment に合う番地と0で渡す。C の関数は、この番地の先を読み書きしない。

### 呼出しの意味

- **順番と回数。** 評価の順は普通の呼出しと同じで、実行が届いた呼出しを、書いた回数だけ行う。結果を使わない呼出しも消さない。同じ引数の二つの呼出しの結果が等しいとはみなさない。
- **結果。** `V` のどの値もありうる。宣言、関数の名前、前の呼出しから、値の範囲を仮定しない。
- **`write` で渡した範囲。** 全体への Change とする（§25.12）。重なりうる要素の現在値の事実を、どの束縛から見たものも残さない。範囲は、渡す前に全体が初期化済みでなければならず、戻った後も初期化済みとして扱う。値は、その型のどの値もありうる。C の関数が書いた個数や、書かなかった場所が元のままであることは、事実にならない。
- **変わらないもの。** `read` で渡した範囲と、渡していない範囲の、要素の現在値の事実は残る。ただし、上の規則で失うものを除く。長さ、寿命、先に読んで束縛した値も変わらない。C の型の ref を `write` で渡しても、ほかの範囲の事実は残る。**これらは、下の「宣言の作者の約束」の1〜3と、入口から来た範囲では §31.1 の C の側の約束の3と7に頼る。** 約束が破れていれば、compiler の証明は成り立たない。
- **重なり。** 二つの引数の範囲が1バイト以上重なり、少なくとも一方が `write` である呼出しは、C の関数を始めずに診断 trap で停止する。C の型の ref は、先頭の番地の1バイトを範囲とする。したがって、同じ object を指す二つの ref は、少なくとも一方が `write` なら、型の名前が違っても止まる。同じ束縛の `ref` を2回渡す呼出しは拒否する。範囲の重なりは、呼ぶ直前に確かめる。両方の範囲の位置と個数が定数で、1バイト以上重なると決まる呼出しは、拒否してよい。同じ要素型の `span` どうしも除かない。`contracts=assume` でも省略しない。
- **`assert` と定数の位置。** `assert` の条件に、`extern(c)` の関数の呼出しを書けない。

### 宣言の作者の約束

次は確かめられない。宣言を書いた作者が、その C の関数について引き受ける。

1. 引数で渡された領域と、`T` の引数を通して届く領域のほかに、Pank が借りている領域を、読み書きせず、解放もしない。範囲の外に触れない。
2. `read` で渡されたものを書き換えない。
3. **`ref` 又は `span` で渡されたものの寿命を終えない。** 解放、`realloc`、所有者の付替えをしない。`T` の object そのものも同じとする。
4. 渡された番地を、呼出しの後まで覚えない。`T` の番地も同じとする。
5. `longjmp` やスレッドの取消しで、この呼出しを飛び越えない。プログラム全体の終了は、ここに含めない。
6. `write` で渡された範囲に、その型の正しい値でないものを残さない。初期化していない値を写して残すことと、`bool` の範囲に0と1のほかの値を書くことを含む。

これらの約束は、その C の関数が呼出しの中で、ほかの関数や `export(c)` の入口を通して行うことも含む。

約束に反する宣言を通した呼出しは未定義動作とし、Pank の保証に含めない。

### 確かめられず、人が約束するもの

| だれが | 何を | 書いてある所 |
| --- | --- | --- |
| 宣言の作者 | C の関数ごとの、上の1〜6 | この節 |
| 宣言の作者 | 可変長引数の関数でないこと。範囲の個数を、C の関数がバイト数でなく要素の個数として読むこと（`void` を指すポインタで受ける関数） | この節の照合 |
| 入口を呼ぶ C | 引数の初期化、寿命、ほかからの書換え | §31.1 の約束の1〜6 |
| 入口を呼ぶ C | **先頭でない所を指す引数の重なり。** C の型の object の途中の欄や、その object が管理する別の領域を指す引数を、その object と一緒に渡さないこと | §31.1 の約束の7 |

最後の行の重なりは、番地の確認では止まらない。確認が見つけるのは、C の型の object の先頭の1バイトとの重なりだけである。

C の関数が別の `export(c)` の関数を呼ぶことは、1〜5 を守る限り許される。

### 宣言と C のヘッダの照合

C の成果物を作る時は、C の側の宣言を持つヘッダを、作る操作の入力として指定する。source には書かない。`extern(c)` の宣言があるのに指定が無ければ拒否する。

生成物は、宣言のとおりの引数で C の関数を呼ぶ形を、そのヘッダの下で C コンパイラに検査させる。次の食い違いはコンパイルを止める。

- 引数の個数。値が変わりうる整数の変換。結果の、値が変わりうる変換
- 指す先の型。ただし、`uint8_t` と `int8_t` は、`char`、`signed char`、`unsigned char` を指すポインタへも渡せる。C の側が `void` を指すポインタの時は、どの要素の型も通り、照合しない。個数の単位が合うことは、作者が守る
- `read` で宣言したものが、C の側で `const` でない
- `unit` と宣言した関数が、C の側で値を返す
- 仮引数の型を書いていない C の宣言（`f()`）

可変長引数の関数であることは、照合では見つからない。宣言してはならず、作者が守る。照合は、上の約束も確かめない。

### この版で選ばないもの

次はどれも、この版では未対応とし、**Deferred** とする。

- C の関数に、初期化していない範囲を埋めさせること。初期化していない値1つを書かせること。どちらも、渡す前に値を入れておく
- C の関数が借り物（ポインタ）を返すこと
- C の持ち主。確保した物を受け取る、渡して解放させる、解放の関数を呼ぶこと
- 番地を覚える関数、呼び返しの関数を渡すこと、`NULL` のありうる `ref`、`cstr`、個数の引数がポインタの直後に無い形、可変長引数、`errno`、C の型の並びと field、C 以外の言語

### 例

```newlang
extern(c, struct list) type List;
unchecked extern(c) fn list_put(l: ref<write,List>, text: span<read,u8>) -> i32;

export(c) fn add_name(nonnull l: ref<write,List>, nonnull text: span<read,u8>) -> i32 {
    if (len(text) == usize(0)) { i32(-1) } else { list_put(l, text) }
}
```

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

<a id="34-v0-draft-174-の-provisional--deferred--implementation-later-一覧"></a>

# 34. v0 の解析能力と公開範囲

§13.5a の現在値の状態、値と place に属する依存の区別、各事実の同一性と遷移後の整合性を用いる。公開 source は各節の選択による。§§24–25 の raw byte、固定 Array／span、全体消費には対応する権限と依存の条件を適用する。内部表現の選択は実装に委ねる。必要な証拠と解析の拡張は [完成判定の設計](../NewLang_v0_Completion_Design.md) に示す。

次の機構の公開 surface は **Deferred** とする。

- raw `Storage` の split / merge（§3.3）と opaque lifetime-root relocation（§24.4–5）
- 動的な claim、§3.2c 以外の owner / receipt、prefix / two-range、動的領域からの whole `Storage` recovery（§15）
- custom backing からの span materialization（§25.10）
- `storage_addr`（§24.1a）、`uintptr` の公開型・変換・座標保証（§9）

target layout の公開 query API（`Layout<T>` 等）と、将来の zero-sized storable object は v0 の公開範囲から Deferred。対象上の実 size／alignment の検査は必要である。
外部 backing からの動的 responsibility の公開 adoption も Deferred（§3.1、§15）。

<a id="341-第一束の-v0-解析能力"></a>

## 34.1 raw bytes と範囲の解析

以下の共通の解析と各行は、この版で選んだ source に対する実装下限である。同じ評価済み Copy 値を不変束縛へ渡すときは、その値の事実を保持する。参照は実 referent と依存を、affine な値は実元と責務を保存する。値の同一性と値を置く新しい place を区別する。

変更・終了・未知の効果で、有効でなくなった値・範囲・occurrence・incarnation に依存する事実を失効させる。各事実の適用先と出所を照合し、合流では実行可能な各辺の result・memory・権限・退出責務の対応を保つ。到達する全辺で成立する場合だけ事実を合流以後に使える。終了する scope に依存する能力・値・memory を退出後に残さない。解析方式は実装に委ね、意味上の違反、下限の未実装、下限外の保守的拒否を区別する。実装は、この版で選んだ source が各規則の意味論と静的保証の条件を満たすことを証明するために、本章の下限を超える解析能力を用いてよい。その証明に下限を超える解析能力を必要とする source は、他の実装でも受理されるとは限らない。

前提を証明できない場合、まず型・範囲・状態を該当する実値上で明示して静的に示す。失敗が普通に起き得る操作には、規範が選ぶ `try_*` を使い失敗を値で扱える。真の値の前提は §8.4 の `assert` で利用者が引き受けられる。§8.2 の `unchecked` は同節が選んだ操作と条件に限る。いずれも各操作の残りの条件と解析の下限を変えない。将来は、値・place・元権限との対応を保ったまま compiler が証明できる範囲を広げ、必要な人の責務を減らす。追加の `try_*` や `unchecked` の選択は、真の前提と発行・終了の責務を区別して別の版で定める。

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| typed lifetime、Domain、貸出と住所の観測（§9–10、§13–14） | initialize は fresh な incarnation を開始する。take/destroy は対応する root を終了し、同じ範囲の空き slot を返す。`addr(p)` の等値は権限を与えない。 | 実際の root、scope、必要な capability・target access、EndRoot と Domain の条件を確認し、貸出や依存の不正な流出を拒否する。 | 既存の字句 scope と有限の明示的な分岐で、実際の original と貸出の依存を追う。到達する各出口で、消費・移送された権限を区別する。 | 静的証明で実 matching Domain・live root・scope を直接使う。真だが未証明の root read の前提だけ §8.2 の `unchecked` を使える。write・EndRoot・権限・scope に代替手段はない。 |
| raw scalar と `storage_len`（§24.0–24.1b） | `storage_len` は live な現 claim の長さを観測する。byte read/write は権限と範囲を要求し、read は Defined のみ、write は当該 byte を Defined にする。 | 実 current claim を確認する。byte 操作では範囲と backing access、read ではさらに Defined を確認する。 | 同じ claim の長さ、定数または同値と確認した不変 offset、既存 guard、same-offset write から読みに届く Defined を扱う。claim の置換や不明な影響から古い証明を引き継がない。 | 実 bounds は比較・分岐又は §8.4 の有効な `assert` で示す。Defined は現 claim に対する実 write 等の由来を確認する。Defined を確認できなければ scalar read は拒否する。 |
| overlap-safe raw copy（§24.2） | 元のsnapshotをコピーし、Defined と Unspecified を保存する。同じ current claim 内では重なりを許し、別々の live BackingRegion 間でも使える。 | copy の入口では、両端の実際の claim、access、加算でwrapしない範囲を確認する。source の Defined は入口の条件に含まれない。後続のscalar readには、snapshotに従って当該byteの Defined を別に確認する。 | 定数・不変値・明示 guard が示す長さと offset を扱う。offset と長さが定数、または一意の値と証明できるときは、既知の Defined 区間をsource snapshotから移し、到達する辺すべてで保持できる分を後続読取りに使う。 | 両端の実範囲は比較・分岐又は §8.4 の有効な `assert` で示す。同じ実 claim と access の証明は必要。Unspecified の byte は scalar read をせず転送できる。 |
| 固定 Array 由来の scoped span（§25.5–25.11） | live Array の ref から同じ mode と scope の span を得る。範囲内の element/subspan を選び、終端の空範囲も表せる。 | 実際の Array と scope の依存、mode、範囲、無効化や逃避を検査する。 | Array の長さと proven subspan の長さ、定数・不変値・明示 guard が与える同じ添字や範囲を扱い、字句 scope と実際の projection に結び付ける。 | 実 `len` と添字・部分範囲を guard 又は §8.4 の有効な `assert` で示す。実 mode・scope・依存は機械側で検査する。一般の範囲非交差の解析はこの下限に含めない。 |

| §8.4 で引き受ける条件 | 適用範囲 |
| --- | --- |
| 値の範囲・除数・添字・長さ | 選択済みの副作用のない `bool` 式で表す。実 operand・live claim／span の長さと同じ値又は現在の version に結びつける。check mode は false で診断 trap、assume mode では真である責務を利用者が負う。 |
| 権限・解放責務・scope・Defined・EndRoot | 実際に発行された権限と access、責務の履行、実 scope、Defined の由来、EndRoot の適格性を compiler が各操作で照合する。`assert` で権限や責務を作り直したり、scope を延長したり、実際の書込みや lifetime の証拠を代用したりできない。 |

`unchecked` は、既に当該 operation で選択された表層と §8.2 の条件に従い、真の前提の証明責務を局所的に引き受けるために用いる。明示的に引き受けた前提はコンパイラが証明した事実と区別して保持する。権限の発行、消費・解放責務の免除、scope の延長や Deferred な入口の選択には使えない。§§24–25 の source では raw 操作・span に新しい author-qualified 形式を選ばない。

<a id="342-第二束の-v0-解析能力"></a>

## 34.2 全体値の移転と退出

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| 完結した non-Copy package の全体移転 | 移転元の value-place が終了し、値に属する元の責務を実際の移転先へ一度渡す。 | 値の同一性、元の権限、依存関係、可用性と置き場所の生存を確認する。 | 既存の発行経路から得た実 whole value を、有限の lexical flow と独立に検査した transparent direct relay の actual、formal、結果に対応させる。同じ Copy 値の不変な別束縛は、その同値が成立する間、選択に使う事実を保つ。 | 静的証明。同じ whole package を対応する正常辺・scope の内側で受け渡す。権限や依存を確定できない場合は手段なし。 |
| package の合流と Return | 実際に通る辺で一つの元を返し、走った辺で生じた他の責務を解消する。Return は function exit になる。 | normal edge の可用性、実際の元と result／post-state の相関、各正常出口の責務を確認する。 | 有限の非循環な reachable edges と実 call に対し、同じ live original を伝える経路、互いに素な既存 pre-slot grants を選択・明示解放する経路、又は §18.1e に従い各辺が一つの live package を渡す経路の相関を追う。元のまま渡す辺と、内容を変えた・組み直した・作り直した・新しく作った物を渡す辺が混ざる場合も含む。合流の後は、結果の `ptr`・`Allocation`・`LifetimeDomain` の対応と一つの責務、全ての辺で示せた内容の事実、全ての辺で同じ live root を渡した時はその root を指す選ぶ前の `ptr` を、後続の証明に使える。package が外側の Domain に属する場合は、全ての辺で同じ Domain の時に限る。一つの package が二つ以上の live root を持つ場合と、package が運ぶ Domain がその package の外の live root も治める場合は、IF の前から Available な package を、腕の tail から元のまま渡す経路に限る。選択の条件と結果の由来との相関を使い、選択前に得た ptr の対象が合流後も live であると示すことは、条件が定数の場合も下限に含めない。 | 静的証明。同じ元を明示して分岐内で処理し、各退出の責務を解消する。選んだ後は、結果の package から得た ptr を使う。相関を保てない操作に手段なし。 |

解析の拡張順と代表観測は [v0 完成判定の設計](../NewLang_v0_Completion_Design.md#第二束の解析拡張と観測) を参照する。

<a id="343-第三束の-v0-解析能力"></a>

## 34.3 backing・型付き寿命・貸出

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| 型を指定した exact grant と失敗 | 成功時だけ一つの元の raw grant が生じる。slot と raw の往復は同じ全範囲と責務を使う。 | source で成立する完成型と target layout、実 grant の範囲・整列、live occupancy と元の対、各正常出口の責務を確認する。 | 確定した型の layout と actual Option success binder から、有限の lexical 移送と明示分岐を通じて同じ grant を追う。複数の独立した成功を別の元として扱い、失敗辺では先に得た各 grant の状態を保持する。 | `try_allocate_one<T>` の失敗は `None`。静的証明で実成功 binder を使い、各辺で matching grant を解放・移転する。layout や元の対応を示せない場合は手段なし。 |
| typed lifetime、Domain、貸出と住所の観測 | 初期化は fresh な root を作り、貸出は同じ live root を scope と mode の範囲で借りる。終了は同じ Domain と live root に対応する。`addr(p)` を観測しても数値から権限は生じない。 | 同じ実 Domain と incarnation、実 access、排他・非逃避、surviving current state、依存を確認する。 | 有限の明示分岐と字句的な nested loan で実際の root・Domain・貸出の対応を追う。Copy ptr の不変な別束縛でも値の同一性を保ち、終了した元と新しい incarnation を区別する。whole root の Copy read は、実際の初期化や置換が残した current package と依存を使う。 | 以前の lifetime や同じ数値の住所から現在の stability を得ない。証明のない checked call は拒否する。author-qualified root read の範囲は §8.2／§10.1 に従う。 |

[完成判定の設計](../NewLang_v0_Completion_Design.md#第三束の解析拡張と観測) に段階的な拡張と証拠を示す。

<a id="344-第四束の-v0-解析能力"></a>

## 34.4 直和型と payload の状態

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| concrete nominal sum の宣言と流通 | 型と variant は名義 identity で決まり、実 payload package を ordinary value-use で受け渡す。 | 型の完結、target layout、完全な variant 解決、exact 型の call／result、Copy／Discardable、各出口への責務の保存を検査する。 | 一つの unit の有限な非循環 by-value 型依存、明示した exact な nominal constructor と direct-call の actual／formal／result を追う。 | 静的証明。完結した具体型と厳密な variant／実 payload を使う。型や target layout が確定しない場合は手段なし。 |
| consuming／borrowed match と occurrence | 実 variant を一度選び、値なら全体を使い、借用なら parent と actual occurrence に依存する ref を得る。 | 網羅性、各 arm の exact 型、mode と scope、consuming discharge、current occurrence と更新の競合を確認する。 | 有限な arm／loan とその入れ子、known direct call で、実 scrutinee、parent／payload occurrence、Change／Reset と生存後の依存を追う。関連する変更で current variant の保証を失効させる。 | 静的証明。各 arm で実 occurrence に対して処理し、衝突する貸出が終了してから更新する。現在の occurrence を示せなければ手段なし。 |

[完成判定の設計](../NewLang_v0_Completion_Design.md#第四束の解析拡張と観測) に必要な証拠と拡張順を示す。

<a id="345-第6ステップの-v0-解析能力"></a>

## 34.5 固定フィールド・リンク・保管

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| 再帰 pointer を持つ固定積、固定 field と Change／Reset | 間接参照の identity と値の内包を分ける。実 field の更新時に固定 incarnation を保ち、該当する conditional occurrence を更新する。 | 型完結、実 root／field、mode と依存、実 current value と効果が及ぶ場所を検査する。 | 有限な field graph、実 lexical scope、distinct sibling、明示された call／分岐の実更新を追う。Copy と不変束縛を通じ、live target と元の Domain の対応を保つ。 | 静的証明。借りた実子・mode・現在値を同じ経路で使う。別名や効果が追えず書き直せない場合は手段なし。 |
| live root の責務を運ぶ carrier と解放 | 実元の責務が全体で移り、別個の実 root と占有は、EndRoot を実行するまで維持される。 | 全出口での matching release／移転、実 call と Alias／Change／Reset、non-Discardable な旧値の処理を検査する。 | 既存の実 grant と有限な whole transport／ordinary match／known direct summary を、実際の caller entry と post-state に結び付ける。別の到達辺の元を混同せず、保管先の whole replace が返した実旧値を exhaustive match の実各辺につなぐ。 | 静的証明。whole move、実旧値の exhaustive match、同じ元の権限と明示解放を使う。元を特定できない場合は手段なし。 |

[完成判定の設計](../NewLang_v0_Completion_Design.md#第6ステップの解析拡張と観測) に拡張順と証拠を示す。

## 34.6 固定領域の公開操作と v0 の境界

| 裁定 | 内容 |
| --- | --- |
| v0 で選ぶ | 現 whole raw の `storage_len`、scalar byte read/write、overlap-safe copy（§24）。適格な Copy 固定 Array の構築・ordinary local・全体 Copy・非 generic 関数の値 parameter／result（§§18.1、25.2b）、実 lexical loan 由来の span と element／subspan（§25.9）、普通の非 generic 関数の span 仮引数と `Option<span<mode,T>>` 仮引数（§25.11）。 |
| v0 で選ぶ | C から Pank の関数を呼ぶ入口 `export(c)`。数、`bool`、`byte`、それらの範囲と固定 Array、C の文字列、中を見ない C の型の ref（§31.1）。 |
| v0 で選ぶ | Pank から C の関数を呼ぶ宣言 `unchecked extern(c) fn` と、中を見ない C の型 `extern(c) type`（§31.2）。 |
| v0 で選ぶ | 長さの等しい二つの span の間で要素をまとめて写す `copy_elements`（§25.6a）。 |
| v0 で選ぶ | 実行時の長さの `HeapArray<T>`。ゼロ初期化する確保、全要素の span、解放、積の field、`loop` の仮引数、持ち主の入替え（§3.2c）。それと、それを持つ積を運ぶ `Option` と利用者の直和（§26.26a）。 |
| v0 で選ぶ | Copy な具体的な直和への `ref` の、普通の非 generic 関数の仮引数（§26.14a）。 |
| v0 で選ぶ | Domain の構成・終了・全体移送、既存 exact-layout と `Option<OneBacking>`、既存の具体的な closed sum（§§3.2a、14.5、26.1）。 |
| Deferred | `HeapArray` を内包する値の置換、`HeapArray` の伸長・初期化しない確保（§3.2c）、address-sensitive value の専用 in-place 終了、追加の Domain・allocator API／failure representation、§13.8 外の lexical loan、non-Copy Array の新規構築・普通の関数値境界、`consume_array`（§25.2a）、Array の Copy 積 field、一般の ref formal（§18.1a）、§25.11 が選ばない span formal、borrowed result、利用者定義 generic sum、追加の sum 使用位置。 |
| Deferred | general external/static backing、device／MMIO と、§§31.1–31.2 を除く public FFI、公開 trap／abort／halt、persistent function pointer。§3.1 の import obligation を保ち、shared／aliased／device view から safe BackingRegion を発行しない。§14 の foreign construction は将来の extension point。対象の検証では private な platform／unchecked hook、実験用の C compatibility frontend や生成 shim を使える。これらは §§31.1–31.2 のほかに、公開の import／FFI source や新たな検証実行の認可を発行しない。§8 の `assert(P)` 等が所定の条件で起こす diagnostic trap と、§29 の fatal diagnostic の扱いは維持する。 |
| 実装側の後工程 | direct C aggregate ABI lowering／aggregate varargs 最適化。最初の実装は厳密な ABI の処理を generated C shim に委ねられる。 |

この裁定は §24 の call entry の範囲・effect、§25 の nonescape、通常の Copy／move と各正常出口での non-Discardable package の処理を検査対象とする。証明の下限と観測は [完成判定の設計](../NewLang_v0_Completion_Design.md#第7ステップの解析拡張と観測) に示す。

§17.4 の typed swap は実値の操作であり、raw／未初期化 memory の交換や一般 relocation へ拡張しない。Storage の現在値と raw representation state、target access、root の配置と governing Domain、値 package の関係は §§3、13.5a、14、24 に従う。値を外へ出さない `store`／`destroy` は §17.4／§14.3 の一つの遷移として surviving dependency を検査する。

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

module、import、visibility、別コンパイル、安定した semantic artifact encoding は Deferred。§28 の一つの意味的単位、名義 identity、関連関数の所属と将来の interface の選択余地を保つ。

## 34.7 数値と値の事実の解析能力

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| 型付き literal と値を保つ変換（§§5.1、5.6、6） | 数学値を対象の範囲に入れる。`byte` と `u8` の対応は全256値で定義する。 | 実型、対象の範囲、元の値の事実を確認する。整数と住所・権限を別に扱う。 | 範囲が分かる実型、定数、明示比較による上下限、既に評価した同値の不変 Copy を扱う。 | 実値を比較・分岐するか、§8.4 の有効な `assert` で値域を示す。変換専用の `try_*`／`unchecked` は Deferred。 |
| 算術と shift（§§5.2–5.5） | 通常算術は表現可能な数学値を返す。modular 算術の該当操作は剰余環に従う。除数は非ゼロで、signed の商には `MIN / -1` の除外がある。同じ組合せ `MIN % -1` の結果は0。shift は §5.5 の型と回数に従う。 | 該当する各前提を到達可能な実行辺について確認する。checked output では target 上でも同じ演算結果と前提を保つ。 | 定数、実型の範囲、明示比較で分岐ごとに確かな非ゼロ・範囲・除外値を使う。Copy や不変束縛が同じ評価済み値を運ぶなら同じ事実を使う。既知の上下限から局所の結果範囲を確認し、普通の実引数等へ値を渡す際にも対応を保つ。`x` と `a` が0以上で、同じ `y` について `x <= a / y` 又は `y == 0` が成り立つ時、`0 <= x * y <= a` を使う。到達する各辺で成立する共通の事実を使い、新しい値や失効した memory の事実は再証明する。 | 同じ実値の範囲・除数・shift count を guard 又は §8.4 の有効な `assert` で示す。選択済み modular 型はその数学的契約で使う。 |

§5.2 の同型 `iN`／`uN`／`usize` の比較は、実値の関係を返す。既存の解析が扱う範囲・非ゼロの事実を、比較の到達辺又は有効な assertion に結びつける。比較演算の追加の結果から、§34.1 の共通規則を越える推論や新たな解析下限は生じない。

```newlang
assert(d != usize(0));
let q = n / d;
```

この例の `n` と `d` は `usize` の束縛とする。`assert` の事実は、除算時の `d` が同じ評価済み値である間に限って使える。

`char` の公開値・構築と同幅ビット再解釈の公開 source は Deferred。意味条件を定めた操作でも、選んでいない宣言・lookup・貸出・authority を使う形は v0 の普通の source の分母へ入らない。 [完成判定と解析拡張の順序](../NewLang_v0_Completion_Design.md#数値と値の流れ)

---

## 34.8 ブロックと通常の関数

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| 字句ブロックと直接呼出し（§§13.5a,c、18–19.1、27.1–4、27.9、28） | 実引数と block item は実行される辺で記述順に一度ずつ評価する。値を Copy 又は全体移転で fresh formal に渡し、正常 tail 又は明示 Return から実結果を得る。 | 厳密な各型、到達辺の外側 non-Copy availability、出口の責務、scope、実引数と実 call effect を検査する。Return は通常の join に混ぜない。 | 一つの unit で署名を宣言順と独立に解決し、未使用でも本体を検査する。有限の非循環な direct call とブロック、IF、選択済み MATCH における有限の効果を、同じ／異なる actual、実 current package、caller post-state に対応づける。仮引数で受け取った `ptr`、又は仮引数の `ref` から作った `ptr` を `loan_read_ptr` で借りる関数は、この下限に含めない。再帰関数の名前解決は通常どおり、汎用 SCC 解析は下限外。ただし、循環する direct call の関数が、引数に Copy の値、`ref`、`span` を取り、参照先と要素を含めて `ptr`、`LifetimeDomain`、持ち主を含まず、結果がそれらも `ref`、`span` も含まない Copy の値である時は、次のどの場合にも前提が成り立つ source を下限に含める。結果がその型のどの値でもある場合、write の `ref` と `span` が指す所が変わる場合、引数どうしが重なる場合。本体から分かる結果や効果の関係を使う証明は、下限に含めない。 | 静的証明。有限な direct helper と明示的な分岐、whole transfer に整理する。再帰の状態要約などが必要で書き直せない場合は手段なし。 |

非循環の既知の Pank 直接呼出しでは、§28.7 の同じ意味的コンパイル単位で本体が利用可能な通常のコンパイルを適合判定の対象とし、その本体又は同じ判定に十分な情報を用いて下限を満たしてよい。本体の参照を省く方式は、§28.8 の呼出し境界の情報と互換性条件に従う。

## 34.9 反復と制御の退出

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| Loop・continue・break（§§27.5–8、27.11） | 初期値を parameter 導入前に評価する。continue で実値を同じ loop の fresh parameter に移す。break は loop の正常結果、return は関数の退出を作る。 | 各後退辺の個数・厳密型・affine conservation・iteration scope・捕獲した外側の non-Copy availability を検査する。break の正常 join と Return を分け、fall-through を拒否する。 | 一つの active loop について、entry と全 reachable continue を含む inductive post-fixpoint を必要とする。実到達辺の定数、保たれる Copy 事実、同じ origin の whole carry と有限分岐を扱う。変化する Copy 事実の近似は、全状態に対して sound なときに許す。§18.1e の package を運ぶ仮引数では、各周の始めに、その周の一つの完結した package で、ほかの仮引数や外側の Available な package とは別の責務であり、package が運ぶ Domain の治める live root はその package の root だけである、とだけ仮定する。entry と全ての reachable continue が、同じ型で、この仮定を満たす package を渡すことを示せれば足りる。内容の事実は、entry と全ての continue で成り立ち、その事実から一周して再び示せる物だけを使う。root が外側の Domain に属する場合は、同じ Domain に属することも仮定し、entry と全ての reachable continue で示す。package が二つ以上の live root を持つ場合は、同じ origin をそのまま運ぶ経路に限る。選ぶ前に得た `ptr` の対象や、仮引数どうしの内容の `ptr` の関係を、周をまたいで示すことは下限に含めない。§26.26a の持ち主の値を運ぶ仮引数にも、同じ仮定と同じ示し方を用いる。root と Domain についての仮定は、`ptr` と Domain を持たないので要らず、持つ `HeapArray` の個数で分けない。長さと要素の事実は、内容の事実である。周の中で持ち主の入替え（§3.2c）が起き得た経路の `continue` は、同じ仮引数を渡していても、別の持ち主を渡すものとして扱う。積の field の入替えも同じである。nested loop production、一般の invariant 推論・複数 owner の循環相関は下限外。 | 静的証明。状態の明示 carry、各 iteration の guard、scope 内の明示処理を使う。静的に追えない循環相関や nested loop を書き直せない場合は手段なし。 |

## 34.10 名義型の完結と明示適用

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| Copy 積と名義 family（§§4、16.4、21.4a、23、28） | 宣言と実型引数が型を識別する。実型の型式への代入を経て、全体構築・分解・値渡しの実値と target layout を決める。 | 型の完結、arity、重複、閉路、厳密な型一致、実 target、元の可用性と各実 field の値を検査する。 | 未使用 family も定義時に検査し、無制約な仮引数に Copy／Discardable を仮定しない。選択した具象型の完結と reuse、複数の配置・実 field・値の区別を追う。generic body、推論、dependent associated call は Deferred。 | 静的証明。適格な実型を明示し、厳密な実 field 型を用意する。未選択の型式・実引数や target layout 証拠を置き換える手段はない。 |

## 34.11 固定 Array と非逃避の反復処理

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| Array の全体構築と状態（§§25.2b、25.9） | 初期化は各 fixed child に対応する。全体の Copy は別の配置を作る。 | 各実要素・scope、Array 全体の availability を検査する。 | 選択済み構築の実型・全初期化・layout を確認する。source で構築できない N／T は意味条件の検証と区別する。 | 静的証明。別の producer が必要なら手段なし。 |

## 34.12 型・値・状態の共通操作

| 規則 | 意味論 | 静的保証 | v0 の解析能力 | 精度不足時の手段 |
| --- | --- | --- | --- | --- |
| 値使用・型・評価順（§§4、6–7、16、19.1、28） | Copy と move、明示 discard、型・宣言の同一性、演算と条件の評価順は各節に従う。 | 各 operand の型・可用性、Discardable と明示的な責務処理、同一の source 順序と失敗時の部分登録の取消しを照合する。 | 実型と評価された値、明示された有限の字句経路と lazy 評価で到達しない辺を区別する。 | 静的証明。型・値の使用や明示条件を適格な形で記す。破棄できない値に暗黙 cleanup を与える手段はない。 |
| typed location と状態の更新（§§10–14、16–17、24） | 適格な ordinary ref に対する read、replace、store、swap の公開条件と状態遷移は §17.4 に従う。状態の更新と root の開始・終了を分ける。 | actual place と mode、実旧値・元の責務・競合・影響を受ける依存を確認する。 | 同一 place と別 place、固定された子、実値の依存と sibling の状態を、有限の更新と正常退出で分けて追う。未選択の操作は概念記法から公開されない。 | 静的証明。実 access と元の対応を操作の位置で再確立する。効果を追えない place に対する一般的な抜け道は無く、手段なし。 |
| assert と前提の失効（§§8.4、20.4） | 副作用のない実 bool による author の前提。check mode は false で診断 trap、assume mode は検査を省略できる。 | 型、前提の origin・実値／version、mutation・call・alias による失効を保持する。assert で実権限は得られない。 | 選んだ比較から得る値の事実を通常の実値・依存と対応させ、同じ値の Copy で保持し、依存先の変更時は失効させる。 | 静的証明。実値を比較して分岐する。真の前提を §8.4 の条件で assert できるが、不足する権限や寿命に使う手段はない。 |
| take の二結果（§§14.2、27.1a） | 実旧値と同じ placement の空 slot を順に別の fresh binding に移す。 | 実 matching root と排他的 Domain、read access、受取りの個数・順序・一括登録、各非破棄責務を検査する。 | 選択済みの `take` の二結果を実旧値と元の範囲に対応づけ、scope と競合を検査する。不正な受取りで部分状態を公開しない。 | 静的証明で実元と排他的貸出を揃え、両方の結果を明示的に処理する。条件を満たせない EndRoot に代替手段はない。 |

<a id="35-v0-draft-173-の判断基準"></a>

# 35. 仕様と完成観測の関係

v0 の完成は [完成判定の設計](../NewLang_v0_Completion_Design.md) の規則単体、合成、安全性、実利用可能性で観測する。独立した source と期待結果を固定し、到達層を記録する。仕様上の合否は本文に従う。
