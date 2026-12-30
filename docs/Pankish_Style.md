# Pankらしい（pankish）書き方

> **この文書の役割：** 初学者とAIが、自由に選んだ構造のまま、コンパイラに何を確かめ続けさせられるかを学ぶ。言語の規則は [v0 仕様書](reference/NewLang_v0_spec.md) が決め、食い違う時は仕様書が優先する。
>
> **勧める構造の一覧ではない。** 配列、木、状態機械、計算の順番は、Cと同じように自由に選んでよい。ここにあるのは、選んだ後の書き方の対である。どの対にも、失う物を書く。
>
> 例は、main `9f7aa67a` のコンパイラで確かめた。どこまで確かめたかは、例ごとに違う（終わりの「確かめ方」）。

## 考え方

Pankでは、データ構造、アルゴリズム、資源管理の方針を、プログラムの要求に合わせて選ぶ。公開のAPIやABI、メモリの配置、走査の回数、退出の条件が要求なら、それも変えない。

選んだ後で、次のことを考える。

**大切な設計上の約束を、人やAIが覚えておく形から、変更のたびに機械が確かめる形へ移せないか。**

例えば、状態を足した時の処理の足し忘れ、資源の解放忘れ、確かめた範囲の外の読取りを、コンパイラに見つけさせる。すべての約束を移せるわけではない。何を機械が確かめ、何を人が確かめ続けるのかを、はっきりさせることも大切である。

先に、約束の種類を分ける。種類が違えば、向く扱いも違う。

| 約束 | 検討する扱い |
| --- | --- |
| 外から来る入力の条件 | 要求のとおりに調べ、要求にある答えを返す |
| 設計上の不変条件 | 型か、コンパイラの証明を優先する |
| 予想される失敗（確保の失敗など） | 結果の型で返し、資源を誰が片づけるかを示す |
| 内部の状態の矛盾 | 証明する。できなければ、`assert` で止める |
| 外の物に頼る前提（Cの関数など） | 境目の1か所に集め、人が点検する |
| 解析の力の限界 | 回避策と、それが要る理由を書く |

入力の誤りに答える枝は、要求の一部で、減らす対象ではない。減らしたいのは、**書き手が「起きない」と思うだけで、コンパイラは証明できていない枝**である。考え違いがあっても、黙って違う答えになり、誰も気づかない。`assert` なら動かした時に止まるが、`contracts=assume` で組み立てると止まらず、人の約束になる。

各節には種類を付けた。**原則**は長く使える考え、**技法**はその書き方の例、**回避策**は今の仕様や実装の限界を補う物で、限界が無くなればやめる。**実験**は、限られた題材で測った結果である。

## 1. 状態を、数でなく名前で持つ

**原則：** 外の表し方は境目に閉じ込め、中では、意味を表す型を使う。状態の番号のほか、エラーの番号、番兵の値、`NULL`、単位、フラグ、ハンドルにも当てはまる。

**守りたい条件：** 状態の種類を足した時に、処理の足し忘れが残らない。

**技法：** 呼ぶ側のCが状態を数で覚えているので、数は避けられない。次は、その数を使う所に直に書いた形である。

```pank 1a
sum State { Size, Data, End }
fn state(n: u8) -> State {
    if (n == u8(0)) { return State::Size; } else { unit };
    if (n == u8(1)) { return State::Data; } else { unit };
    assert(n == u8(2));
    State::End
}
fn in_data(n: u8) -> bool { n == u8(1) }
fn step(kept: ref<write,u8>, last: bool) -> unit {
    match state(read(kept)) {
        Size => { store(kept, u8(1)) },
        Data => { store(kept, if (last) { u8(2) } else { u8(0) }) },
        End => { unit },
    }
}
```

次は、数を書く所を `state` と `number` の1組だけにした形である。

```pank 1b
sum State { Size, Data, End }
fn state(n: u8) -> State {
    if (n == u8(0)) { return State::Size; } else { unit };
    if (n == u8(1)) { return State::Data; } else { unit };
    assert(n == u8(2));
    State::End
}
fn number(s: State) -> u8 { match s { Size => { u8(0) }, Data => { u8(1) }, End => { u8(2) }, } }
fn in_data(n: u8) -> bool { match state(n) { Size => { false }, Data => { true }, End => { false }, } }
fn step(kept: ref<write,u8>, last: bool) -> unit {
    match state(read(kept)) {
        Size => { store(kept, number(State::Data)) },
        Data => { store(kept, number(if (last) { State::End } else { State::Size })) },
        End => { unit },
    }
}
```

- **機械が止める誤り：** `Size` と `Data` の間に `Note` を足すと、2つ目の形は、`number`、`in_data`、`step` のどれも、直すまで通らない（`P6-EXHAUSTIVENESS`）。1つ目の形で止まるのは `step` だけで、番号がずれた `in_data` の `u8(1)` は、直し忘れても通る。picohttpparserの書き直した版では、実際にこの直し忘れがコンパイルも上流の試験も通った。
- **人に残る確認：** 番号と状態の対応の正しさ。**`state` の直し忘れは、`assert` が止めるとは限らない。** `Note` を1に入れ、`Data` を2、`End` を3へずらした時に `state` だけ古いままだと、1は `Data`、2は `End` と読まれ、どちらも止まらない。止まるのは3だけで、`contracts=assume` ではそれも止まらない。
- **対応は試験で確かめる。** 外の対応表との一致と、往復の両方が要る。往復だけでは、2つの関数を同じように間違えた時に見つからない。

```pank 1c
fn table() -> unit {
    let size = number(State::Size);
    let data = number(State::Data);
    let end = number(State::End);
    assert(size == u8(0) && data == u8(1) && end == u8(2));      // 外の対応表
    let a = number(state(u8(0)));
    let b = number(state(u8(1)));
    let c = number(state(u8(2)));
    assert(a == u8(0) && b == u8(1) && c == u8(2));              // 往復
}
```

- **番号が少なければ、全部試す。** `u8` なら、Cの側から256個の番号を全部渡し、表に無い番号で止まることも確かめられる。上の直し忘れは、この試験で見つかった。
- **原因の切り分け：** `in_data` の直し忘れが見えないのは、**書き方**が原因で、2つ目の形で防げる。数との変換が要るのは**言語の仕様**が原因（`struct` の欄に `sum` を置けない、§16.4。値を指定する列挙は仕様に無い）。実装の漏れではない。

## 2. 起きないはずの条件を、起きない形にする

**原則：** 前提を、受け取る形そのものに含める。含められない前提は、破れたら止まるようにする。

**守りたい条件：** 考え違いがあった時に、黙って違う答えにならない。

`b` の `start` から `end` までの、終わりの空白を除く。`end` が `b` の中にあることは、この関数には分からないので、1行目の枝が要る。

```pank 2a
fn trimmed_end(b: span<read,u8>, start: usize, end: usize) -> usize {
    if (end > len(b)) { return end; } else { unit };      // 起きないはず。来たら、黙って違う答え
    loop (e = end) {
        if (e <= start) { return e; } else { unit };
        if (read(element(b, e - usize(1))) == u8(32)) { continue(e - usize(1)); } else { return e; }
    }
}
```

**技法：** 調べる文字だけを受け取れば、この関数からは、起きないはずの条件が無くなる。

```pank 2b
fn trimmed(text: span<read,u8>) -> usize {
    loop (n = len(text)) {
        if (n == usize(0)) { return n; } else { unit };
        if (read(element(text, n - usize(1))) == u8(32)) { continue(n - usize(1)); } else { return n; }
    }
}
```

**2つの戻り値は、数え始めが違う。** `"abcDEF   xyz"` の3から9までを調べると、`trimmed_end` は元の入力での位置の6を、`trimmed` は渡した部分での位置の3を返す。元の位置が要る呼出し元は、切る前の確かめと、戻す足し算を引き受ける。

```pank 2c
fn trimmed_at(b: span<read,u8>, start: usize, end: usize) -> Option<usize> {
    if (start > end || end > len(b)) { return Option<usize>::None; } else { unit };
    let text = subspan(b, start, end - start);
    let n = trimmed(text);
    let size = len(text);
    assert(n <= size);                                    // trimmed の約束。今は証明できない
    Option<usize>::Some(start + n)
}
```

| 確かめ | 2aの形 | 2bと2cの形 |
| --- | --- | --- |
| 読む所が範囲の中 | 関数の中の枝に頼る | **消えた。** 空かどうかの確かめだけで証明される |
| `start <= end <= len(b)` | `end` だけを見て、破れても黙って答える | **呼出し元へ移った。** 忘れると断られ、破れたら `None` |
| 元の位置へ戻す足し算 | 要らない | **呼出し元に増えた。** `n <= len(text)` を、もう一度 `assert` で示す |

- **機械が止める誤り：** どの形も、確かめを消せば断られる。2cの `assert` を消すと、`start + n` が断られる（`USIZE-ADDITION-PRECISION`）。
- **人に残る確認：** 2aでは、枝が本当に働かないこと。2cでは、切る所が要求に合っていること、戻し忘れや二重の戻しが無いこと。
- **形を変えられない時は `assert` にする。** 2aなら、枝の代わりに `let n = len(b); assert(end <= n);` と書く。違う答えになるより、止まる方が見つかる。ただし、正しい入力で止まれば、それも誤りである。`contracts=assume` では止まらず、破れれば NewLang UB になる。
- **`assert` を使えるのは、どの呼出しでも真だと請け合える時だけ。** 普通の `fn` は、型の合うどの値でも呼べるので、破れうる前提は `Option` などで返す（仕様書の§§8.4、20.4）。1bの `state` も、表に無い番号が来うるなら `Option<State>` を返す。
- **「確認なし」と数えない。** picohttpparserの書き直した版は、こういう枝を10か所に持ち、読みの証明33のうち4つがそれに頼る。`assert` を `if` に変えただけで、保証は増えていない。
- **今の実装の線（回避策）：** 2cの `assert` は、呼んだ関数の結果の範囲が、呼ぶ側の証明に使えないために要る。

## 3. どの入力の、どこか

**原則：** 位置と、それが指す入力を、離さない。

**守りたい条件：** ある入力で見つけた位置を、別の入力に使わない。元の入力を解放した後に、次の入力へ使うことも含む。

位置は数なので、どの入力の物かを覚えていない。次の関数は、`old` の位置を `patch` に使っても通る。

```pank 3a
fn at_place(input: span<read,u8>, at: usize) -> Option<u8> {
    if (at < len(input)) { Option<u8>::Some(read(element(input, at))) } else { Option<u8>::None }
}
fn mixed(old: span<read,u8>, patch: span<read,u8>, at_in_old: usize) -> Option<u8> { at_place(patch, at_in_old) }
```

### 3.1 切って、部分を渡す（技法）

受け取る関数に、見てよい部分だけを渡し、何文字使ったかを返させる。

```pank 3b
fn digits(s: span<read,u8>) -> usize {
    loop (n = usize(0)) {
        if (n >= len(s)) { return n; } else { unit };
        let c = read(element(s, n));
        if (c >= u8(48) && c <= u8(57)) { continue(n + usize(1)); } else { return n; }
    }
}
fn after_number(s: span<read,u8>) -> Option<u8> {
    let n = digits(s);
    if (n >= len(s)) { return Option<u8>::None; } else { unit };   // 元から要る確かめ。次の行の証明にもなる
    let rest = subspan(s, n, len(s) - n);
    Option<u8>::Some(read(element(rest, usize(0))))
}
```

- **機械が止める誤り：** 切る前の確かめ忘れ（`INTEGER-ARITHMETIC-PRECISION`、`SPAN-SUBSPAN-BOUNDS`）。渡した部分の外を読むこと。貸している間に解放すること。
- **人に残る確認：** 切る所が正しいこと。`rest` と `s` の取り違え。同じ型の `span` を2つ渡す時の順。
- **失う物：** 数を2度読むなど、同じ所を余分にたどりやすい。下の表のとおり、短い入力では遅くなることがある。
- **今の仕様の線：** `span` は返せず、`struct` に入れられず、くり返しの変数にもできない（§25.11）。だから、結果として残す位置は数になる。
- **今の実装の線（回避策）：** `digits(s)` が `len(s)` 以下であることは、呼んだ側の証明には使えない。もう一度比べる。

### 3.2 「入力と、その中の位置」を1つの型にする（技法）

入力の持ち主と位置を1つの `struct` に入れ、小さな関数だけで触る。役割ごとに型を分ける。

```pank 3c
struct Old { data: HeapArray<u8> }
struct Patch { data: HeapArray<u8>, at: usize }
fn next(patch: ref<write,Patch>) -> Option<u8> {
    let s = array_span(patch@data);
    let at = read(patch@at);
    if (at >= len(s)) { return Option<u8>::None; } else { unit };
    store(patch@at, at + usize(1));
    Option<u8>::Some(read(element(s, at)))
}
fn close(patch: Patch) -> unit { let Patch { data, at } = patch; release_heap(data) }
```

- **機械が止める誤り：** `next` に `Old` を渡すこと（`P3-TYPE-MISMATCH`）。`close` の後に使うこと（`P3-USE-AFTER-CONSUME`）。`close` を忘れること（`P5-SCOPE-OBLIGATION`）。`next` の中の確かめ忘れ（`SPAN-ELEMENT-BOUNDS`）。
- **人に残る確認：** `at` を外から直に書かないこと。書かれても範囲の外は読まないが、答えは変わる。型を作る所で、中身を入れ違えないこと。
- **型が分けるのは役割だけ。** `Old` と `Patch` の渡し違えは止まるが、同じ `Patch` 型の2つの取り違え（個体）と、同じ `Patch` を進める前と後の取り違え（時点）は、型では分からない。
- **失う物：** 入力を持てる時にしか使えない。借りた入力では、写す費用が要る。picohttpparserのように「入力を写さない」ことが約束なら、使えない。
- **今の仕様の線：** 欄を外から隠す仕組みは無い（§28.6 は Deferred）。

同じ「範囲と、その中の位置」を、ほかの2つの形でも試した。仕事は、カンマで区切った数の合計である。

「直接読む」は解放済みのメモリを読むこと、「残った位置」は、元の入力を解放した後に、その位置を次の有効な入力へ使うことである。後の方は、メモリの誤りではなく、違う答えになる。

| 形 | 生きている別の入力との取り違え | 解放した入力を直接読む | 残った位置を次の入力へ使う | 位置を外から書く | 速さ、元のCを1（gcc 14／Clang） |
| --- | --- | --- | --- | --- | --- |
| 入力を持つ `struct` | 位置は入力と離れない。型を分ければ、渡し違えも止まる | 止まる | 位置だけが残らない | 通る | 1.19／1.00（入口の写しを含む） |
| 長さと位置の `struct`。入力は隣に渡す | 通る | 止まる | **通る** | 通る | 1.05／0.98 |
| Cの `struct`（番地が3つ）を、Cの関数2つで触る | 位置は入力と離れない | **人の約束** | 位置だけが残らない | **止まる** | 1.33／0.96 |
| 参考：切って渡す | 上の3.1 | 止まる | 位置を持たない。結果として残した数は、上の行と同じ | 位置を持たない | 1.60／1.70（数を2度読む） |

どの行でも、Pankのコードから解放済みの入力を直接読む形は、コンパイラが断る（`P3-USE-AFTER-CONSUME`、`P3-REF-CONFLICT`）。例外は、Cの `struct` の中の番地で、Pankからは見えない。

### 3.3 比べた結果（実験）

2つの入力（元のファイルと差分）から新しいファイルを作る小さな仕事を、3つの形で書いた。文字の並びを使う所を、1つずつ別の入力に入れ替えた。

| 形 | 入れ替えた所 | コンパイルが止めた | 通った |
| --- | ---: | ---: | ---: |
| 全体と位置を渡す | 18 | 13 | 5 |
| 切って、部分を渡す | 25 | 21 | 4 |
| 型を分けて、持つ | 16 | 14 | 2 |

- **位置を渡す形でも、多くは止まる。** 長さを比べた相手と読む相手が違うと、証明が切れるからである。通ったのは、主に関数へ渡す所だった。
- 型を分けた形で通った2つは、Cから受け取る入口にある。中には無かった。
- 1つの小さな題材の数で、ほかの仕事での割合ではない。

picohttpparserの解析（復号を除く）では、位置を渡す形と、切って渡す形を比べた。

| | 位置を渡す（P2） | 切って渡す（P3） |
| --- | ---: | ---: |
| 文字の並びと、その中の位置を両方受け取る関数 | 12 / 18 | 1 / 16 |
| 両方を渡す呼出し | 27 | 2 |
| 位置を使って切る、読む所 | 13 | 22 |
| 来たら黙って違う答えになる枝 | 5 | 1 |
| 行 | 169 | 197 |
| 速さ、元のCを1（短い要求、長い要求、応答、長い値）、gcc 14 | 1.47、1.32、1.47、1.50 | 1.54、1.47、1.87、1.12 |
| 同じ、Clang | 1.26、1.08、1.08、1.35 | 1.44、1.20、1.41、1.22 |

P3には、このほかに、受け取った文字の並びの長さを見る枝が3つあり、試した範囲では働かなかった。長さが違えば「HTTPの版ではない」などと答える枝で、来ても答えは正しい。

P3は、行が増え、短い入力では遅い。得は、**渡された範囲の外を読まないことを、呼出し先だけで確かめやすくなる**ことである。渡された範囲が要求に合っているかは、呼出し元の確認に残る。点検の費用が本当に減るかは測っていない。

### 3.4 どれを選ぶか

| 入力 | 向く形 |
| --- | --- |
| 借りた物で、調べる間は動かない | 切って渡す。残す位置だけを数にする |
| 自分で持てる。または、2つ以上を同時に扱う | 型にする |
| その場で詰める、伸ばす、移す | 位置。元の入力の名前を、変数か型の名前に残す |

## 4. 外の約束は、境目の1か所に集める

**原則：** コンパイラが見えない物に頼る前提（Cの関数、`unchecked`）は、小さな関数1つに閉じ込める。その前で渡す物を確かめ、後で受け取った物を確かめる。

### 4.1 出力の配列（技法）

**守りたい条件：** 呼ぶ側の配列の外へ書かない。

```pank 4
struct Header { at: usize, size: usize }
fn put(out: span<write,Header>, i: usize, h: Header) -> bool {
    if (i >= len(out)) { return false; } else { unit };
    store(element(out, i), h);
    true
}
```

- **機械が止める誤り：** 確かめ忘れ（`SPAN-ELEMENT-BOUNDS`）。
- **人に残る確認：** 何個まで書いたかを、呼ぶ側へ正しく返すこと。
- **今の仕様の線：** Cから `struct` の配列は受け取れない（`EXPORT-PARAMETER`、§31.1）。Cの小さな関数（`unchecked extern(c)`）に書かせる形は動くが、**個数の確かめを忘れてもコンパイルは通る。** 書く所をその1つに集め、上限の確かめをすぐ前に置く。

### 4.2 Cの関数の前と後（技法）

**守りたい条件：** Cの関数が返した個数を、確かめずに信じない。

```pank 4b
unchecked extern(c) fn c_fill(out: span<write,u8>) -> i32;    // 書いた個数か、失敗なら負の数
fn fill(out: span<write,u8>) -> Option<usize> {
    let r = c_fill(out);                                      // 前：渡すのは、書いてよい範囲だけ
    if (r < i32(0)) { return Option<usize>::None; } else { unit };
    let n = usize(r);
    if (n > len(out)) { return Option<usize>::None; } else { unit };   // 後：約束より多ければ、信じない
    Option<usize>::Some(n)
}
```

- **機械が止める誤り：** 負の数の確かめ忘れ（`NUMERIC-CONVERSION-PRECISION`）。
- **人に残る確認：** `n > len(out)` の確かめ。**忘れても、この関数はコンパイルを通る。** ほかに、C の関数が範囲の外に触れないこと、渡した番地を覚えないこと、解放しないこと（§31.2 の作者の約束）。

## 5. 古い値と今の値を、書き分ける

**原則：** 確かめた時の値で計算したいなら、名前を付けて使う。今の値で計算したいなら、読み直す。どちらを意図したかが、ソースに残る。

**守りたい条件：** 0でないと確かめた値で割る。

次は、確かめた時の値で割る形である。

```pank 5a
struct Page { size: usize, used: usize }
fn pages(p: ref<write,Page>, n: usize) -> usize {
    let size = read(p@size);
    if (size == usize(0)) { return usize(0); } else { unit };
    store(p@used, n);
    n / size
}
```

次は、今の値で割る形である。

```pank 5b
struct Page { size: usize, used: usize }
fn pages_now(p: ref<write,Page>, n: usize) -> usize {
    if (read(p@size) == usize(0)) { return usize(0); } else { unit };
    store(p@used, n);
    n / read(p@size)
}
```

- **機械が止める誤り：** どちらの形も、確かめ忘れは断られる（`USIZE-DIVISION-NONZERO`）。違いは、間に `size` への書込みが入った時に出る。**読み直す形は、もう一度確かめるまで断られる。** 呼んだ関数の中で書いても同じである。名前を付けた形は、そのまま通り、古い値で割る。
- **人に残る確認：** 名前を付けた形で、古い値を使ってよいか。
- **選び方：** 間で変わってはいけない値なら、読み直す形が向く。変わっても古い値で計算するのが要求なら、名前を付ける。
- **`ref` を2つ受け取る時：** `q@size` に書いた後で `p@size` を読み直す関数は、定義だけなら通る。同じ物を2つに渡す呼出し（`f(w, w, n)`）があると、`n` が0でないと分からない限り、その呼出しで断られる。
- **回避策は要らなくなった。** main `a5341244` では、書いていない欄でも、読み直した値の事実が残らず、名前を付けるしかなかった。[#2569](https://github.com/wakairo/NewLang_Compiler/issues/2569) の直しで、書いていない欄の事実は残る。

## 6. 二重バッファは読む側と書く側を切り替える

ループの引数で二つの持ち主を交換する形が `P14-LOOP-PRECISION` で止まったら、元の領域と持ち主は同じ場所に置き、`bool` をループで運んで読む側と書く側を選ぶ。旗を一度反転すれば、次回の役割が交換される。この形なら、各領域の実 `ptr`・`Allocation`・`LifetimeDomain` の対応を維持したまま、処理が終わった後に両方を片づけられる。 [実rootを固定する実行例](https://github.com/wakairo/NewLang_Evidence/blob/3d4b801bbbb5e1e46d486e55a5b5a5dc641ab279/cycle26_m/controls/cases/ptr_roles.pank)

`HeapArray` を持つ構造体でfield自体を交換する必要がある場合は、ループの外に置いた構造体のfieldを、予備の配列と `replace` で順に入れ替える書き方もある。予備配列の確保が失敗した回ではfieldの対応と旗を保ち、交換が成功した回だけ役割を更新する。Flag方式は予備配列の確保が不要で、fieldを交換する方式には予備の確保・解放と失敗経路が加わる。 [確保失敗を含む実行例](https://github.com/wakairo/NewLang_Evidence/blob/3d4b801bbbb5e1e46d486e55a5b5a5dc641ab279/cycle26_m/controls/cases/heap_spare_guarded.pank) [両例の実行記録](https://github.com/wakairo/NewLang_Evidence/blob/3d4b801bbbb5e1e46d486e55a5b5a5dc641ab279/cycle26_m/controls/observed/native.json)

## 7. 今は書けない形（将来の機能）

ここまでの回避策と混ぜないこと。どれも仕様に無く、採否は決まっていない。

| 形 | 書けたら変わること | 失う物 |
| --- | --- | --- |
| 引数から借りた `span` を返す | 「切って渡す」形で、呼んだ側がもう一度比べる所が減る | 「この結果はこの引数から借りた」を、型か検査に足す |
| `span` を `struct` に入れる（範囲と、その中の位置） | 3.2の形が、写さずに、借りた入力でも使える | 同じ。持っている間、入力を伸ばせず、解放できない |
| 欄を隠す | 3.2の `at` を、決めた関数だけが書ける | モジュールの設計が要る |
| 「結果は `len(s)` 以下」を関数の約束にする | 起きないはずの枝が減る | 約束の書き方と検査が要る |

## 確かめ方

例を確かめたコンパイラは main `9f7aa67a`。例ごとに、確かめた段階が違う。3章の速さと個数は、main `a5341244` で測った。

| 例 | CHECK | 変更した時の検出 | 動かした結果（GCC 14、Clang） | 2つの形の答えが同じこと |
| --- | --- | --- | --- | --- |
| 1a、1b、1c | 済 | 済 | 1bと1c：256個の番号を全部 | していない |
| 2a、2b、2c | 済 | 済 | 済 | 2aと2c：6文字までの `A` と空白の並び全部。範囲の正しい2,815通りで同じ。正しくない7,472通りでは、2cは `None` |
| 3a、3b、3c、4、4b、5a、5b | 済 | 済 | していない | していない |

- 「CHECK」は、空の `main` を足して `--check` を通すことである。Cの生成と実行は含まない。
- 道具と結果：[check.py](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/doc/check.py)（[結果](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/doc/check.txt)）、[native.py](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/doc/native.py)（[結果](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/doc/native.txt)）。
- 3.2の表：[run.sh](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/cursor/run.sh)（[結果](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/cursor/run.txt)）と、誤りの [wrong.txt](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/cursor/wrong.txt)。
- 3.3の表：[swap.py](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/two/swap.py)（[結果](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/two/swap.txt)）、[count.py](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/pico/count.py)（[結果](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/pico/count.txt)）、[speed.sh](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/pico/speed.sh)（[結果](https://github.com/wakairo/NewLang_Evidence/blob/1cd7ca4657415a6243ad19f9deff9ffe4048686e/pankish/pico/speed.txt)）。
- コンパイラを新しくしたら、流し直す。説明と違う診断が出れば、この文書の方が古い。
