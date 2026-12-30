# はじめてのPankプログラム

[READMEの手順](../README.md#build-and-run-an-example) でコンパイラをビルドする。リポジトリの作業ディレクトリで、次を `first.nl` として保存する。

```pank
fn next(value: u8) -> u8 {
    if (value < u8(255)) { value + u8(1) } else { value }
}

fn main() -> unit {
    let small = next(u8(7));
    let last = next(u8(255));
    assert(small == u8(8));
    assert(last == u8(255));
    unit
}
```

`value: u8` は引数の型、`-> u8` は結果の型を示す。`if` は値を返す。足す側では `value < 255` を検査器が使え、もう一方の枝は上限値を返す。`let` で呼出し結果を束縛し、`main` の最後には `unit` を返す。

```sh
./build-frontend/newlangc --check first.nl
./build-frontend/newlangc --contracts=check --emit-c17-to build-frontend/first.c first.nl
gcc-14 -std=c17 -Wall -Wextra -Wpedantic -Werror -fstack-clash-protection \
  build-frontend/first.c -o build-frontend/first
./build-frontend/first
```

実行は終了0で、出力はない。`if` 全体を `value + u8(1)` に置き換えて `--check` を実行すると、`value` が上限値のときに足し算が成立する根拠が得られず、コンパイラが拒否する。

次に [二つのフィールドを入れ替える既存例](../examples/device_settings_swap.nl) を読むと、`loan_write` のブロック内だけで値を書き換え、`replace` が旧値を返す形を確認できる。 [Pankish Style](Pankish_Style.md) · [検査と責任の境界](NewLang_Guarantees.md)
