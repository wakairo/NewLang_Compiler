# Track T · PR 用の候補（必須外）

[裁定](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7990414145)。
[candidate.tsv](candidate.tsv) は構成・試験名・担当する組または回帰・理由を各1行で示す。
[生成器](matrix.py) が直積から必要な射影を作り、担当のない組、固有の担当がない行、一覧のずれを拒否する。
担当は実装を読んで割り当てたもの。別の試験が偶然同じ故障を拾うこともある。全登録からの最小集合の証明は目的にしない。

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

各行は別々の仕様上の操作。例えば API 単体には CLI の出力先がないため、行をまたぐ直積は定義しない。
各行の中で除外した組はない。仕様上の拒否は成立する観測として含める。
短い例は [examples.py](examples.py) で生成または既存入力から読み、p2331 の実行・拒否判定を共用する。

## 再現

通常の compiler-ci と同じ構成・hook でビルドし、各構成で対応する1行を実行する。

```sh
python3 ci/minimum/matrix.py
python3 ci/minimum/run.py GCC build-gcc
python3 ci/minimum/run.py UBSan build-ubsan
python3 ci/minimum/run.py ASan build-asan
```

[固定した過去記録](https://github.com/wakairo/NewLang_Evidence/tree/496ca3ac40c365d66821a099dd58fa3de2dbe6e5/archive/cycle6-ci-tiers)
の history.json を使い、`python3 ci/minimum/matrix.py --archive /path/to/history.json` で
Timeout と Not Run を除く失敗46版を [history.tsv](history.tsv) の構成・試験と突き合わせる。
34版は現行登録、12版は当時だけの独立R登録10件。後者は archive と明示して現在の実行数に含めない。
現在も登録された独立R試験は GCC で全て追加する。履歴照合は46版の再ビルドではない。
過去の故障については [Tの対照](../../docs/Compiler_CI_2453.md) と
[Cの対照](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7988881586)
で実際に検出した試験を維持する。症状が出ない対照は検出に数えない。
