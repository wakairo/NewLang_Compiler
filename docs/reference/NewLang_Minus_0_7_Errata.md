# Pank Minus 0.7 の errata と、その後の追加

適合を測る時の分母は、版の本文と、下の「errata」だけとする。「追加」は別の列で測る。

- **版：** tag `spec-minus-0.7`（commit `06551992b3b22aa69e22d0e0a208da1550b597a3`）の [本文](https://github.com/wakairo/NewLang_Compiler/blob/spec-minus-0.7/docs/reference/NewLang_v0_spec.md)
- **照合した main：** `3ec29202994b3732206a35dd55a0ecbad39bdb26`
- **errata に入れる物：** 版の文の誤り、矛盾、書き漏れ。新しい機能は入れない。版の文からは決まらなかったことや、版の文を狭めたことは、そう書く。

## errata

| 番号 | 節 | 版の文の問題 | 直した文 | 受理への影響 |
| --- | --- | --- | --- | --- |
| E1 | §§16.1、27.1 | 同じ scope にある名前をもう一度束縛できるかを、§27.1a（2つの結果の受取り）にしか書いていない。普通の `let` と全体分解の文は黙っている | 束縛名は、その字句 scope でまだ導入されていない名前とする。消費済みの束縛の名前も、もう使えない。内側の scope では、外側と同じ名前を導入してよい | **版は書いていなかった。後で拒否と決めた。** 実装が先に拒否していた。§16.1 には本文に反映済み（`7644e67a`） |
| E2 | §§5.2、7.4 | `a + b + c` を書けるかを直接書いた文が無い。§7.4 が「一般のグループ化括弧、比較の連鎖、算術との一般的な優先順位は選ばない」と書くだけである | 算術、shift、比較の二項演算は、一つの式に一つだけ書ける。項の中でさらに計算する時は、`let` で受けるか、字句 block `{ … }` を項に置く。`&&` と `\|\|` の列は §7.4 に従う | 変わらない |
| E3 | §5.6 | 「この節で定義する型の組」と書きながら、固定幅の整数どうしの組を挙げていない。`usize` と `mN` の変換は認めるが、保つべき `mN` の値を決めていない | 値変換の組は、`iN`、`uN`、`usize` のうち異なる二つの型、`usize` と `mN` の両方向、`byte` と `u8` の両方向とする。変換での `mN` の値は、0以上 2^N 未満の代表とする。同じ型どうし、固定幅の `iN`／`uN` と `mN`、`mN` どうし、`byte` と `u8` 以外、`bool` との変換は、この版では定義しない | `usize` と `mN` の変換は**版の中**（版の時は未実装。main `8df83439` は受理する）。`mN` の代表は、**版は書いていなかった。後で決めた。** ほかは変わらない。[裁定](https://github.com/wakairo/NewLang_Compiler/issues/2546#issuecomment-8091949941) |
| E4 | §§18.1、18.1a、18.1c、34.6 | §18.1 の例と §18.1a は `ref` の仮引数を使うのに、§34.6 は「一般の ref formal」を Deferred とする。どこまでが「一般」かが無い | 普通の非 generic 関数は、数値型、`bool`、`byte`、完成した積への `ref` を仮引数にできる。具体的な直和への `ref` は §18.1c に従う。§34.6 の「一般の ref formal」は、このほかの `ref` を指す | **版の中。** §34.6 の「一般の」は、版の例が使う `ref` を除いた残りと読む。積への `ref` は、版の時の実装は断り、今は受理する |
| E5 | §§5.1a、5.2、6.2 | `bool` どうし、`byte` どうしの `==` があるかを書いていない | `bool` と `byte` に比較の演算は定義しない。`byte` は `u8` へ変換して比べる | 変わらない |
| E6 | §29 | スタック領域が足りなくなった時に、何を守るかを書いていない | スタック領域の枯渇は、プログラムの異常終了を引き起こしてよい。ただし、メモリ安全性が損なわれてはならない。実装は、用いる方法と、成り立つ環境の条件を示す。全文は §29 の「スタック領域の枯渇」 | 変わらない。**版は書いていなかった。後で決めた**（[オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8135709236)）。実装が満たす条件と、満たさない所は [スタックが足りなくなった時の安全](../NewLang_Stack_Safety.md) |
| E7 | §§13.5c、19.2–19.5、25.2a、25.2b、34.6、34.11 | `consume_array` を選びながら、それが要る唯一の値（non-Copy の要素を持つ Array）の構築を §25.2b と §34.6 が Deferred としている | `consume_array` と、その引数にだけ現れる callable block の source を Deferred とする。non-Copy の要素を持つ Array の構築を選ぶ版で、一緒に選ぶ。意味条件の文は残す | **版を狭めた**（[オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8151781184)）。今の版では、それが要る値を作れない。書けなくなる計算は無い（span と `loop` で書ける）。受理していた source も無い |
| E8 | §§28.7–9、34.8 | §28.7 が単位内の本体利用を認めていることと、§34.8 の非循環呼出しの下限との関係を書いていない | 非循環の既知の Pank 直接呼出しでは、§28.7 の同じ意味的コンパイル単位で本体が利用可能な通常のコンパイルを適合判定の対象とし、その本体又は同じ判定に十分な情報を用いて下限を満たしてよい。本体の参照を省く方式は、§28.8 の呼出し境界の情報と互換性条件に従う。 | §28.7 の適用と、本体を要約へ置き換える際の下限の維持を明記。循環呼出しは §34.8 の型と保守的条件で判定する。 [Mの裁定](https://github.com/wakairo/NewLang_Evidence/blob/57d12ed1268b1ea120cba72bbe1f6a389901ac91/cycle26_m/judgment/README.md) · [互換性に関するオーナー追記](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8206357284) |
| E9 | §§16.3.7、16.4、17.1、26.26a | 積の field に置ける型の一覧に、`HeapArray<T>` を持つ積と、自分への link を持つ積が無い。§3.2c は「積を通して内包する」形を前提にした文を持つ。§17.1 の借り方と §26.26a の「持ち主の値」も、一段の積だけを書く | `HeapArray<T>` だけを責務として持つ完成した積と、§16.3 の自分への link を持つ完成した積を、別の積の field に置ける。責務、全体の移転、部分移動の禁止、`ptr` の由来の規則は、外の積にそのまま掛かる。内側の積を借りる形（§17.1）と、外の積を直和で運ぶ形（§26.26a）も、深さで決めない | **版は書いていなかった。後で決めた**（[C](https://github.com/wakairo/NewLang_Compiler/issues/2662#issuecomment-8270134835) と [追加](https://github.com/wakairo/NewLang_Compiler/issues/2662#issuecomment-8270291389) ）。実装は先に受理していた。§16.4 が field として Deferred とする直和、`ptr`、Array は変わらない |
| E10 | §§10、10.2 | `ptr` が読み書きの権利を運ぶことを、§14.2 が「ptr token が保持する access evidence」と触れるだけで、`ptr` の性質と `ref` から `ptr` を作る規則に書いていない | `initialize` が返した `ptr` は元の領域の権利を、`ref` から作った `ptr` は元の `ref` の mode に従う権利を持つ。その `ptr` から、元の mode を超える `ref` は作れない。写し、移転、合流、関数の呼出しは、この権利を増やさない | 変わらない。**版は書いていなかった。** 実装は前から断る。くり返しで持ち主を取り替えた時だけ通した不具合は [#2684](https://github.com/wakairo/NewLang_Compiler/issues/2684) で直した（[C](https://github.com/wakairo/NewLang_Compiler/issues/2687#issuecomment-8298012763)） |
| E11 | §34.8（§13.8） | §13.8 の `loan_read_ptr(p)` は、`p` が仮引数の時に、先が局所の変数であることを誰が示すかを書いていない。仮引数の `ref` から `ptr` を作った時も同じである。§34.8 の下限に入るかも決まらない | 仮引数で受け取った `ptr`、又は仮引数の `ref` から作った `ptr` を `loan_read_ptr` で借りる関数は、§34.8 の下限に含めない | 変わらない。**版は書いていなかった。後で決めた**（[オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2596#issuecomment-8302619414)）。仮引数の `ref` から作った `ptr` は、先がヒープの根でもあり得る同じ理由で足した。実装は前からどちらも断る。受け取った `ref` をそのまま読むか、呼ぶ側で借りて `ref<read,T>` を渡せば、同じ計算を書ける |

**E7 で、適合の表の分母を99行から98行へ減らした。達成した行が増えたのではない。** 達成は、減らす前も後も94行である（main `8df83439`、[測定](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8151593370)）。

E1 の理由で断られる正しそうな例は、適合の失敗に数えず、別の列に数えて残す。今は独立の測定の原本4件である（[記録](https://github.com/wakairo/NewLang_Compiler/issues/2477#issuecomment-8033570825)）。

E3 の `usize` と `mN` の変換は、§5.6 の「`usize` と他の数値型の間」と、`mN` を数値型に含める §5.1 による。断られる正しい例は、適合の失敗に数える。[第13回の裁定](https://github.com/wakairo/NewLang_Compiler/issues/2523#issuecomment-8080462840)のうち、この変換を「定義していない」とした部分は、版の文を狭めた誤りなので取り消した。`u32` と `m32` のような固定幅との直接の変換は版に無く、追加の候補とする。

## 追加

| 番号 | 規則 | 節（波及した節） | 決定 |
| --- | --- | --- | --- |
| A1 | 全体分解で、受け取る名前を変える `field: name` | §16.1（§3.2a） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2489) |
| A2 | `span` と `Option<span>` の仮引数 | §25.11（§§18.1、25.2b、25.9、26.2、34.6） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8048546212) |
| A3 | 型を書いた `Option<span<read,T>>::Some(…)` の中身の弱化 | §25.8 | [C](https://github.com/wakairo/NewLang_Compiler/issues/2503#issuecomment-8056330309) |
| A4 | 実行時の長さの配列 `HeapArray<T>` と、それを持つ積 | §3.2c（§§4.4、15、16.3.7、17.1、17.4、25.9、25.10、34、34.6） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8048683371) |
| A5 | C から Pank を呼ぶ入口 `export(c)` | §31.1（§§18.1、25.11、28.1、29、31、34.6） | [C](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8066842965) |
| A6 | 固定 Array への `ref` の、普通の関数の仮引数 | §31.1 の表の後の一文 | A5 と同じ |
| A7 | 要素をまとめて写す `copy_elements` | §25.6a（§34.6） | [C](https://github.com/wakairo/NewLang_Compiler/issues/2491#issuecomment-8066860488) |
| A8 | Pank から C を呼ぶ宣言 `extern(c)` と、中を見ない C の型 | §31.2（§§13.5c、18.1、29、31、31.1、34.6） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2531#issuecomment-8080748100) |
| A9 | 持ち主を運ぶ直和と `Option` | §26.26a（§§3.2c、16.3.7、18.1e、26.1、26.2、34.6） | [C](https://github.com/wakairo/NewLang_Compiler/issues/2533#issuecomment-8087225587) |
| A10 | `HeapArray<T>` の持ち主の入替え。`ref<write,HeapArray<T>>` 越しの `replace` | §3.2c（§§17.1、17.4、34.6） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8110029281) |
| A11 | Copy な具体的な直和への `ref` の、普通の関数の仮引数。main `8df83439` は、local の貸出し、固定 Array の要素、直和の payload、仮引数の中継から渡す形を受理する | §26.14a（§§18.1c、34.6） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8110029281) |
| A12 | 1つの式に2つ以上の二項演算を書く時の、結びつく順 | §5.2（§7.4） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118215312) |
| A13 | `bool` の否定 `!` | §7.4 | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118266863) |
| A14 | `assert` の中の計算、`len`、`!`、`{ }` | §8.4 | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118323510) |
| A15 | 商で確かめた積の範囲 | §34.7 | [C](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8118386818) |
| A16 | 生きている二つの持ち主の一つを、`if` の腕の末尾で選んで返す形 | §18.1e（§34.2） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2560#issuecomment-8119178097) |
| A17 | 循環する関数の呼出しの解析の下限と、深さの上限 | §34.8（§§27.5、29） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8120690124) |
| A19 | 腕や周の中で変えた・組み直した・作り直した・新しく作った持ち主と、異なる持ち主を、IF・MATCH・`break`・`continue`・`return` で選んで渡す形 | §§18.1e、34.2、34.9 | オーナー（ [3形](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8281066126) ）と [C](https://github.com/wakairo/NewLang_Compiler/issues/2657#issuecomment-8281433395) |
| A20 | `HeapArray<T>` と、それを持つ積を、`loop` の仮引数で運び、取り替える形 | §3.2c（§§18.1e、34.6、34.9） | [オーナー](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8297713164)。積も含む読みと、入替えの後の `continue` の一文は [C](https://github.com/wakairo/NewLang_Compiler/issues/2688#issuecomment-8298013050) |
| A21 | 呼出し先の本体を渡さない方式を選ぶ時の、情報の読み方。書いていないことを「無い」と結論できる条件と、引受けを証明と分けること | §28.8 | [C](https://github.com/wakairo/NewLang_Compiler/issues/2698#issuecomment-8304111493)。今の版の受理は変わらない |

A9 は、§18.1e の「別 origin を相関させる汎用 MATCH／loop の ownership result は Deferred」に、「この制限は、本節の live root と raw grant の package についてのもの」と範囲を書き足した。`Allocation` などを運ぶ値の扱いは、版から変わらない。その Deferred の文は、A19 で外した。

A10〜A17、A19〜A21 は、版の適合の残りに数えない。A18 の番号は使っていない。A11 は、E4 の「具体的な直和への `ref` は §18.1c に従う」を追加として広げる。版の分母では E4 のまま読む。

### 追加の中の直し（本文に反映済み）

- **A8、§31.2 の重なり：** [決まった文](https://github.com/wakairo/NewLang_Compiler/issues/2535#issuecomment-8088585167) に替えた（`a592c123`）。
- **E4 と A6、`ref` の仮引数の範囲：** 「一般の ref formal」が何を指すかを §18.1a の1か所に書き、§§25.2b と 34.6 はそこを指す。選ぶ範囲は変わらない。main `7d3e04ad` は、固定 Array への `ref` を、§31.1 の範囲より広く受理する（要素が積、固定 Array、`Option<u8>` の時と、個数が0の時）。`unit` への `ref` も受理する。広い分は、この版の約束ではない。逆に、`Allocation`、`Storage`、`LifetimeDomain` を持つ完成した積への `ref` は、E4 の文が選ぶが、同じ main は断る。仕様は狭めず、実装の未達とする。

## 実装の不具合の知らせ

仕様の変更ではない。適合の分母も変わらない。

| 影響する版 | 起きたこと | 直した版 | 利用者がすること |
| --- | --- | --- | --- |
| main `73012644`（2026-12-27）から `1eeda388` まで。`compiler-minus-0.7`（`e3295614`）を含む。長さの種類は `73012644` から、関係の種類は `8d58c902`（2026-12-29）から（ [調べ方と限界](https://github.com/wakairo/NewLang_Compiler/issues/2670#issuecomment-8281481259) ） | 合流とくり返しの後に、成り立たない事実を残した。`HeapArray` を入れ替えた後の古い長さと、くり返しで変わる値どうしの関係の2種類。範囲外の読取りをするプログラムを受理した（ [#2670](https://github.com/wakairo/NewLang_Compiler/issues/2670) ） | main `62e6b4e3` 以後 | 更新し、前の版で受理した結果を全部検査し直す。それまでは、この2つの形を含む受理を、メモリと算術の安全の根拠にしない |
| PR 2691（#2596）より前の main。`compiler-minus-0.7` と `0.7.1` を含む | `Array<Option<u8>,4>` を借りた中で、`array_element(r, usize(1))` の形を受理した。§25.2 は、この書き方を公開していない | PR 2691 以後は断る | `element(array_span(r), usize(1))` と書く。自分で宣言した `array_element` という関数は、今までどおり使える |
| 同じ | `unit` でない結果を返す `main` を持つ unit から、本体の形によっては、結果を捨てる実行プログラムを作った。§28.1 の入口は `fn main() -> unit` だけである | PR 2691 以後は、実行するプログラムのCを作る時に断る。`--check` と、`export(c)` の成果物は変わらない | `main` の結果を `unit` にする。値を確かめるなら `assert` を使う |

## 言い換えだけの変更

無い。上のほかに本文で変わったのは、追加した節への参照だけである。
