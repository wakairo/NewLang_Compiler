# Track T · 通常 PR の必須試験

[採用判定](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7997581368) と [必須範囲・運用](../../docs/Compiler_CI_2453.md) を参照。
[無作為抽出と判定の記録](ROUND2.md) は採用前の固定集合に対するもの。Cの再判定は事前指定の20件で19件、全体で40件中35件を検出した。見逃した5件の検出試験は GCC で固定した。

[裁定](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7990414145)。
[candidate.tsv](candidate.tsv) は構成・試験名・担当する組または回帰・理由を各1行で示す。
[生成器](matrix.py) が直積から必要な射影を作り、担当のない組、理由のない行、一覧のずれを拒否する。
担当は実装を読んで割り当てたもの。別の試験が偶然同じ故障を拾うこともある。[オーナー補足](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7990845694)に従い、理由が重なる試験は見直す。1件ずつ削った証明を合格条件にしない。

|仕様上の観測単位|代表値|強さ|
|---|---|---|
|所有・借用・合流|局所値 / 確保した領域、read / write、if / match|3。両腕を呼び、合流後に値を読み、確保した場合は破棄・返却する|
|整数の範囲証明・更新・ループ|端点を除外 / 含む、増分 / 減分、break / return|3。弱いガードは精度不足で拒否、強いガードは端点の値まで実行|
|整数の端点|符号なし / あり、8 / 64 bit、加算 / 減算|2。4入力で12ペア|
|仕様上の拒否・出力|break と continue の型、参照の持出し2種、引数のmodeと型、失効したpointer × CHECK / stdout / 既存 / 不在|2。診断・exit 3・出力保存|
|公開API|source、字句、診断、型、値、domain、状態遷移、loan × 正例 / 不正入力|2|
|確保失敗と再試行|Copy / resource × 登録 / CHECK|2|
|確保失敗と出力保存|helper / 逐次writer × CHECK / 既存 / 不在|2|
|ループへの持越し|範囲の事実 / 場所 × 有効 / 無効|2|
|捕捉した変更（§3.2b、13.5、34.5）|6 / 9回の変更 × 元のroot / 閉じたloan|2。入れ子matchの捕捉元と最後の値|
|捕捉した値のC17実行（§13、14、34.5）|確保失敗 / 完了 × 更新 / 解放|2。実際の更新数と解放先を観測|
|責務の引渡し（§18.1b–d）|保管 / その場で解放 × 元の名前 / 改名|2。名前に依存しない両経路|
|保管の境界（§16.3、18.1c）|引受け / 取出し / 解放 × 正例 / 拒否|2。二重使用、取り違え、解放忘れ|
|Copyの合流（§16.4、26.1、27）|積 / 和 × 合流先 / 元の値|2。if の両腕と match の実 payload|
|和の値（§26）|空 / Ready / Cached × 置換前 / 置換後|2。tag と payload の再観測|
|貸出中の置換（§7、11、17、18）|先頭 / 末尾のフィールド × 初回 / 2回目の呼出し|2。退避した旧値と兄弟フィールド|
|アドレス（§9、10）|比較 / offset / 剰余 × 正例 / 拒否|2。型と範囲を区別|
|整数の縮小（§5.4、5.6）|除算 / 剰余 × 証明可 / 不可|2。結果の範囲を次の変換へ渡す|
|Arrayとspan（§25）|要素 / 部分span × 正例 / 拒否|2。空の末尾と境界外を区別|

各行は別々の仕様上の操作。例えば API 単体には CLI の出力先がないため、行をまたぐ直積は定義しない。
各行の中で除外した組はない。仕様上の拒否は成立する観測として含める。
章との対応を確認した結果、§3–14 の既存の型、値、借用、整数ループに加え、§15–18 の責務と合流、
§25–27 の要素、和、制御、§29・33 の拒否と確保失敗を別に観測する。
ここで捕捉するのは現行の nested match が外側から保持する root で、§19.3 の汎用 callable block や
escaping closure 全般の実装を仮定しない。非目標や将来の機能、全章の適合証明はカバー数に含めない。
短い例は [examples.py](examples.py) で生成または既存入力から読み、p2331 の実行・拒否判定を共用する。

## 再現

通常の compiler-ci と同じ構成・hook で空のディレクトリにビルドし、各構成で対応する1行を実行する。
[selection.py](selection.py) は下記の固定対象に加え、[seconds.tsv](seconds.tsv) で構成別に0.2秒未満または未計測の登録と変更した試験群を選ぶ。
手元で `tests/p123/` の変更を再現する場合は `NEWLANG_TEST_PREFIXES='["p123"]'` を設定する。

```sh
python3 ci/minimum/matrix.py
python3 ci/minimum/run.py GCC build-gcc
python3 ci/minimum/run.py UBSan build-ubsan
python3 ci/minimum/run.py ASan build-asan
```

[固定した過去記録](https://github.com/wakairo/NewLang_Evidence/tree/496ca3ac40c365d66821a099dd58fa3de2dbe6e5/archive/cycle6-ci-tiers)
の history.json を使い、`python3 ci/minimum/matrix.py --archive /path/to/history.json` で
Timeout と Not Run を除く失敗46版を [history.tsv](history.tsv) の構成・試験と突き合わせる。
28版は現行登録、12版は当時だけの独立R登録10件、6版は `LiveTail` 専用のC17経路だけを調べ、経路と一緒に消した3件（#2476）。後の2つは archive と明示して現在の実行数に含めない。
現在も登録された独立R試験は GCC で全て追加する。履歴照合は46版の再ビルドではない。
過去の故障については [Tの対照](../../docs/Compiler_CI_2453.md) と
[Cの対照](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7988881586)
で実際に検出した試験を維持する。症状が出ない対照は検出に数えない。

## 全入力の確認と手入れ

GCC と ASan で各1回、追跡中の全 `.nl` に対して CLI の通常出力を捨て、終了コードと先頭の診断コードだけを
[期待表](corpus.tsv) と照合する。新規・削除・改名も検出する。異常終了は表に登録できない。
これは現状からの変化を知らせるための観測で、未実装状態の維持を仕様として要求しない。
機能追加では仕様に基づく例を有効にし、期待値が変わる入力を同じ PR で更新する。

```sh
# ファイルの追加・削除をインデックスに反映した後で実行
python3 ci/minimum/corpus.py build-gcc/newlangc --record > /tmp/observed.tsv
diff -u ci/minimum/corpus.tsv /tmp/observed.tsv
```

[tests/generated](../../tests/generated) の405本は、PR で流れない試験（GCC で0.2秒以上）が実行中に作る入力の代表である（#2535）。
試験番号と、断る終了コード・先頭診断の組ごとに、一番短い1本を選んだ。置き場所の `pNNNN` は作る試験の番号（複数なら最初の1つ）。
405本は main `fb4fdf46` の答えと、当時の試験の入力で固定した。[generated.py](generated.py) は同じ規則の選び直し用で、`fb4fdf46` の答えと
main `cafbdc70` の試験の入力では、405本のうち394本が同じになる。違いの多くは、その間に書き換えた試験から来る。
期待が変わったら、ほかの行と同じく仕様と照合して直す。選び直しは必須ではない。入力の集め方と経過は
[Evidence](https://github.com/wakairo/NewLang_Evidence/tree/479989ff50591b59fcac1d04b0e4135480a80f4f/archive/cycle14-required-ci) にある。
**全件の代わりにはならない。** 広く触る変更を統合した版では、これまでどおり全件を1回流す。

仕様上の根拠と差分を照合して該当行だけを直す。CI では自動更新しない。PR 本文に変更行数と理由を書く。
出力が成功のまま値だけが変わる場合は native 実行、公開 API や失敗時の後始末は個別試験が担う。

## 初回実験（検出試験を先に予想していたため、独立評価には使わない）

[投入表](faults.tsv) の0は育成、1〜30は別の評価用。表の行番号と式は b1d387d3 の src/ 用。
旧版の再現はこの PR のコミットを checkout した状態で行う。通常の CI は故障版を作らない。

```sh
. .deps/activate.sh
tmp=$(mktemp -d)
python3 ci/minimum/prepare.py "$tmp/tree"
CC=gcc-14 cmake -S "$tmp/tree" -B "$tmp/build" -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_PROJECT_INCLUDE="$tmp/tree/cmake/independent-r-tests-hook.cmake"
cmake --build "$tmp/build" --parallel 4
python3 ci/minimum/compare.py "$tmp/build" "$tmp/log"
```

prepare.py は checkout の外の新規ディレクトリに git archive を展開する。
再リンクを繰り返さずに済むよう、表の式を隔離した src/ 内だけで条件式にする。
T2453_CASE が未設定なら元の式。整数を1個指定すると、その行だけが変更後の式になる。
実際のビルドは同じで、正常版と各故障版を別プロセスで起動する。
0は `T2453_CASE=0 ctest --test-dir "$tmp/build" -R '^semantic_failure\.unit$' --output-on-failure` で再現できる。
一部の既存試験は出力の上書きを禁止するため、候補全体を再測定する際はビルドディレクトリを新しくする。

compare.py は Full と候補で別々に失敗を観測する。表の末尾2列は最初に試す順番。
Full は GCC Debug の実登録から、候補はその中の選定分と短い例から実行する。
どちらも失敗を1件確認すればその集合が赤になるので打ち切れる。両側で同じ試験を使う場合も別に起動する。
対照で成功した試験だけが有効。未実行、時間切れ、準備の失敗は検出扱いしない。
最初の試験で検出できなければ他の登録にも広げる。UNRESOLVED は見逃しとも合格とも数えない。
各実行の標準出力と標準エラーは log に分けて保存し、原因を点検してから集計する。

## 固定対象の根拠と時間の測り方

上記 history.json の失敗 HEAD ごとに、Timeout と Not Run 以外を検出とする。
各構成の全登録で検出した版数と、その構成だけの版数は次のとおり。

|構成|過去46版中|単独|PR候補|
|---|---:|---:|---|
|GCC Debug|43|0|通常の仕様・回帰・短い例。新しい故障の主な比較対象|
|UBSan|46|1|GCC で拾えない p9_exit と p2391。残る1版は既に ASan の p1123 で拾う|
|ASan|45|0|p1123 の CLI メモリと p1738 の後始末。過去の対照で実検出した2件|
|Clang|45|0|ビルド、起動と LLVM C API。format 検査は既存 CI に残す|
|GCC Release|43|0|ビルド、起動と LLVM C API|
|Production|43|0|LLVM なしのビルド、起動、CHECK と C17/native|

構成を減らす単位は試験。ツールチェーン固有のビルド失敗はこの表に含まない。
上記 times.json では p1773 の逐次 writer は ASan 139.99秒、GCC 32.44秒。
p1738 と同じ漏れを検出し、別の検出実績はないため、p1773 の出力保存を GCC に移した。
初版の ASan 3件はローカルで複数ビルドと競合し、時間切れがあった。既存の上限は変更しない。

[任意の計測](../../.github/workflows/compiler-trial.yml) は候補を変更する PR と手動実行に限定する。
6ジョブの経過時間は待ち時間、checkout、SDK 準備、ビルド、起動を含めて測る。#2461 は .github/ 変更のため必須側が Full、試行側が通常 PR の範囲となる。

## 育成での差分

故障0では公開 API で引数を上限より1個多く登録したときの失敗種別を変えた。
初版 GCC の33登録と27例、UBSan 2登録は全て通った。Full の semantic_failure.unit は
tests/unit/semantic_test.c の limits_tests で正常版に成功、故障版に失敗した。
この1登録を GCC に追加する。上限超過の返り値と失敗後の状態を同時に検査できる。
この対照と同じ不具合での再試行は、新規30件の成績に含めない。
