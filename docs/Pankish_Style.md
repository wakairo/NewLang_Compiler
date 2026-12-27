# Pankらしい（pankish）書き方

> **この文書の役割：** 初学者とAIが、自由に選んだ構造のまま、コンパイラに何を確かめ続けさせられるかを学ぶ。言語の規則は [v0 仕様書](reference/NewLang_v0_spec.md) が決め、食い違う時は仕様書が優先する。
>
> **勧める構造の一覧ではない。** 配列、木、状態機械、計算の順番は、Cと同じように自由に選んでよい。ここにあるのは、選んだ後の書き方の対である。どの対にも、失う物を書く。
>
> 例は全部、main `a5341244` で確かめた（終わりの「確かめ方」）。

## 考え方

Cから受け継いで保つのは、データのつながり方と、計算とメモリのオーダーである。関数の分け方、番地を位置や範囲にすること、くり返しの形は、変えてよい。

変える時の問いは1つ。**「大事な約束を、人の記憶から、変更のたびに機械が確かめる形へ移せるか」。** 約束の置き場所は4つあり、上ほど良い。

| 置き場所 | 約束が破れた時 |
| --- | --- |
| 型か証明 | コンパイルが止まる |
| 要求にある答えを返す枝 | 決めた答えになる |
| `assert` | 動かした時に止まる（`contracts=assume` では、人の約束になる） |
| 注釈、起きないはずの枝（書き手がそう思うだけで、コンパイラは証明できていない枝） | **気づかない** |

## 1. 状態を、数でなく名前で持つ

**守りたい条件：** 状態の種類を足した時に、直し忘れが残らない。

呼ぶ側のCが状態を数で覚えているので、数は避けられない。次は、その数を使う所に直に書いた形である。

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
- **人に残る確認：** `state` と `number` が逆の対応であること。`state` に新しい数を足し忘れると、動かした時に `assert` で止まる。
- **原因の切り分け：** 直し忘れが見えないのは、**書き方**が原因で、2つ目の形で防げる。数との変換が要るのは**言語の仕様**が原因（`struct` の欄に `sum` を置けない、§16.4。値を指定する列挙は仕様に無い）。実装の漏れではない。

## 2. 起きないはずの条件を、起きない形にする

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

調べる文字だけを受け取れば、起きないはずの条件が無くなる。

```pank 2b
fn trimmed(text: span<read,u8>) -> usize {
    loop (n = len(text)) {
        if (n == usize(0)) { return n; } else { unit };
        if (read(element(text, n - usize(1))) == u8(32)) { continue(n - usize(1)); } else { return n; }
    }
}
```

- **機械が止める誤り：** どちらの形も、確かめを消せば断られる。2つ目の形は、空かどうかの確かめだけで全部証明される。
- **人に残る確認：** 1つ目の形では、枝が本当に働かないこと。2つ目の形では、呼ぶ側が正しい所で切ったこと。
- **枝を無くせない時：** `let n = len(b); assert(end <= n);` と書く。考え違いは、黙った違う答えでなく、止まる形になる。ただし `contracts=assume` では止まらず、NewLang UB になる。
- **「確認なし」と数えない。** picohttpparserの書き直した版は、こういう枝を10か所に持ち、読みの証明33のうち4つがそれに頼る。`assert` を `if` に変えただけで、保証は増えていない。
- **形を変えられない時は `assert` にする。** 違う答えになるより、止まる方が見つかる。ただし、正しい入力で止まれば、それも誤りである。

## 3. どの入力の、どこか

**守りたい条件：** ある入力で見つけた位置を、別の入力や、解放した後の入力に使わない。

位置は数なので、どの入力の物かを覚えていない。次の関数は、`old` の位置を `patch` に使っても通る。

```pank 3a
fn at_place(input: span<read,u8>, at: usize) -> Option<u8> {
    if (at < len(input)) { Option<u8>::Some(read(element(input, at))) } else { Option<u8>::None }
}
fn mixed(old: span<read,u8>, patch: span<read,u8>, at_in_old: usize) -> Option<u8> { at_place(patch, at_in_old) }
```

### 3.1 切って、部分を渡す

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
- **今の実装の線：** `digits(s)` が `len(s)` 以下であることは、呼んだ側の証明には使えない。もう一度比べる。

### 3.2 「入力と、その中の位置」を1つの型にする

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
- **失う物：** 入力を持てる時にしか使えない。借りた入力では、写す費用が要る。picohttpparserのように「入力を写さない」ことが約束なら、使えない。
- **今の仕様の線：** 欄を外から隠す仕組みは無い（§28.6 は Deferred）。

同じ「範囲と、その中の位置」を、ほかの2つの形でも試した。仕事は、カンマで区切った数の合計である。

| 形 | 別の入力との取り違え | 解放した後の使用 | 位置を外から書く | 速さ、元のCを1（gcc 14／Clang） |
| --- | --- | --- | --- | --- |
| 入力を持つ `struct` | 位置は入力と離れない。型を分ければ、渡し違えも止まる | 止まる | 通る | 1.19／1.00（入口の写しを含む） |
| 長さと位置の `struct`。入力は隣に渡す | 通る | 通る | 通る | 1.05／0.98 |
| Cの `struct`（番地が3つ）を、Cの関数2つで触る | 位置は入力と離れない | 人の約束 | **止まる** | 1.33／0.96 |
| 参考：切って渡す | 上の3.1 | 止まる | 位置を持たない | 1.60／1.70（数を2度読む） |

### 3.3 比べた結果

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

P3は、行が増え、短い入力では遅い。**得は、関数を1つ読む時に、ほかを読まずに済むこと**で、点検の費用が本当に減るかは測っていない。

### 3.4 どれを選ぶか

| 入力 | 向く形 |
| --- | --- |
| 借りた物で、調べる間は動かない | 切って渡す。残す位置だけを数にする |
| 自分で持てる。または、2つ以上を同時に扱う | 型にする |
| その場で詰める、伸ばす、移す | 位置。元の入力の名前を、変数か型の名前に残す |

## 4. 出力の配列の約束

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

## 5. 確かめた値は、名前を付けて使う

**守りたい条件：** 0でないと確かめた値で割る。

```pank 5
struct Page { size: usize, used: usize }
fn pages(p: ref<write,Page>, n: usize) -> usize {
    let size = read(p@size);
    if (size == usize(0)) { return usize(0); } else { unit };
    store(p@used, n);
    n / size
}
```

- **機械が止める誤り：** 確かめ忘れ（`USIZE-DIVISION-NONZERO`）。確かめた後に `read(p@size)` を読み直して割る形も、同じ診断で断られる。
- **人に残る確認：** 途中で `size` の欄を書いたなら、古い値を使ってよいか。
- **今の実装だけの線：** 引数の `ref` では、間に書込みが無くても、読み直した値の事実は残らなかった。書いていない欄の事実を残す直しは [#2569](https://github.com/wakairo/NewLang_Compiler/issues/2569) で進んでいる。入った後は、この節の例を流し直す。

## 6. 今は書けない形（将来の機能）

ここまでの回避策と混ぜないこと。どれも仕様に無く、採否は決まっていない。

| 形 | 書けたら変わること | 失う物 |
| --- | --- | --- |
| 引数から借りた `span` を返す | 「切って渡す」形で、呼んだ側がもう一度比べる所が減る | 「この結果はこの引数から借りた」を、型か検査に足す |
| `span` を `struct` に入れる（範囲と、その中の位置） | 3.2の形が、写さずに、借りた入力でも使える | 同じ。持っている間、入力を伸ばせず、解放できない |
| 欄を隠す | 3.2の `at` を、決めた関数だけが書ける | モジュールの設計が要る |
| 「結果は `len(s)` 以下」を関数の約束にする | 起きないはずの枝が減る | 約束の書き方と検査が要る |

## 確かめ方

例を取り出して流す道具と、3.3の数の元は、NewLang_Evidence の branch `claude/project-thread-chgefz` の `pankish/` にある（`doc/check.py`、`two/swap.py`、`pico/count.py`、`pico/speed.sh`、`cursor/run.sh`）。
