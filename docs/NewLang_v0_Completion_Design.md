# v0 完成判定の設計

対象は [CURRENT_SPEC](reference/CURRENT_SPEC.md) が選ぶ仕様。照合済みの版は Pank Minus 0.7。過去の測定結果は、測定した当時の版に紐付けて読む。

縮約・確定した [v0 仕様](reference/NewLang_v0_spec.md) を実装したかを、次の四観点で判定する。個別の検証手段と段階的な解析の拡張をここに記録する。仕様の記述を短くした量や、テスト件数を完成度に換算しない。

| 観点 | 合格に必要な観測 |
| --- | --- |
| 規則単体 | 残した規則を普通の source で使い、結果と状態が規範どおりになる。 |
| 規則の合成 | 複数の機構を組み合わせ、値・元の権限・失敗側の責務が、各出口で規範どおりに伝わる。 |
| 安全性 | 権限、寿命、状態、値のそれぞれで、違反する例と証明範囲外の例を区別して記録する。ordinary safe な利用で成立したと確認できない前提は拒否する。 |
| 利用可能性 | 独立に作られたプログラムが、入力個別の例外を要求せず、通常 CLI の source、CHECK、必要な検証、C17/native の順で期待結果に達する。 |

確定した規則から S の直交性行列の軸を選ぶ。個々の規則の基本例に加え、同じ値の別束縛、live な外側の束縛を参照するネスト、制御と状態変化の交差を各リスクに合わせて重ねる。すべての組合せを代表例で網羅したとは扱わない。提供する保証に応じて、独立例、実行結果、型・内部不変条件の検証、独立審査などを組み合わせる。

規範と必要な表層の確定後に、P/S/C から独立した作者が代表プログラムを作る。期待結果と拒否理由を先に固定し、その入力と既存の証拠を観測に用いる。約束した規則と観点を行にし、最初に止まる層、理由、根拠、実行済みかどうかを記録する。観測済みの規則単体の成功を、合成・安全性・通常利用の成功として繰り上げない。

## Minus 0.7を締める条件

版の範囲は [Minus 0.7の本文とerrata](reference/NewLang_Minus_0_7_Errata.md) で固定する。固定正例・負例を使い、規則ごとに必要な層を照合する。実行できる正例では通常CHECK、C17、実値・状態と各退出を確認する。負例は目的の規則での拒否と公開出力の保全を確認する。静的な条項やライブラリ境界に必要な根拠は行ごとに示す。

| 分類 | 完成時の扱い |
| --- | --- |
| 仕様が要求し、実装と適合根拠が揃う | 完了。 |
| 仕様が要求するが未実装、または誤った意味診断で拒否 | 実装を修復し、正負と実行を再検証。 |
| 仕様が要求するが設計上の未裁定がある | errataで採否と文面を裁定し、影響する正負を再検証。 |
| 仕様が許す証明精度による拒否、または要約だけで完結しない | 通常入口の適合と、書き方・性能・要約の実用上の課題をそれぞれ根拠付きで記録。 |
| Deferred | 版の完了条件から除外。 |
| 保証の根拠が不足 | 独立審査、実行、または閉じた構造の照合を追加。 |

完了判定の時点では、固定した一覧の未実装・未裁定errata・保証根拠不足を0行にする。根拠は採用した版のtreeと、必要な独立審査・全件CIで照合する。新しい有効な対照で未達が見つかった場合は一覧へ追加する。

### 第26回の開始時点の一覧

通常CLIの固定基線は `569d7452c85284e4d437b567eda9417f9938abb8`。旧条項表のV/E 99行を再実行し、E7の `consume_array` を除く98行では旧判定を満たす96行、修復1行（§18.1c）、負例の根拠不足1行（§5.3）。この後、Mが§5.3の算術結果の型まで見える対照を追加して基線で実測したので、旧98行に対する判定は **完了97、修復1、根拠不足0**。表の `compiles` と `not asked` は、当該条項で要求する観測の種類を表す。 [全行の実測・分類](https://github.com/wakairo/NewLang_Evidence/blob/f57ea95c35accce64fec24064ec0a67e89ccc5bf/cycle26/c-completion/baseline-matrix.tsv) [§5.3の元と追加の対照](https://github.com/wakairo/NewLang_Evidence/tree/3d4b801bbbb5e1e46d486e55a5b5a5dc641ab279/cycle26_m/controls/modular)

追加の合成・境界は次の11行。§18.1cの旧条項行は上の修復1行に数えた。

| 節 | 確認する形 | 分類 | 根拠 |
| --- | --- | --- | --- |
| §§18.1a–c、26.1、26.26a | 旧値を返す保管、両結果での責務を含む六操作 | 完了 | [独立Fの通常・負例・確保失敗](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8203863375) |
| §§13.5c、18.1a、26.1 | 確保する直接関数が成功時に同じ実ownerを包んで返し、失敗時は空を返す | 修復対象 | [固定正例09と基線結果](https://github.com/wakairo/NewLang_Evidence/tree/670e20b610de4e2890e234fa75a28b5d4037e07c/advisor-probes/compiler-569d7452) |
| §§18.1a、26.1、26.11 | 受取不可の枝で未消費の同じownerを返し、受取済みの枝と区別する | 修復対象 | [固定正例11・13と基線結果](https://github.com/wakairo/NewLang_Evidence/tree/670e20b610de4e2890e234fa75a28b5d4037e07c/advisor-probes/compiler-569d7452) |
| §§18.1a、26.1、26.12 | 実ownerを直和で包んで直接呼出しの結果として返す | 修復対象 | [固定正例 `d_wrap` の裁定](https://github.com/wakairo/NewLang_Evidence/blob/57d12ed1268b1ea120cba72bbe1f6a389901ac91/cycle26_m/judgment/README.md) |
| §§16.3.7、26.1、26.28 | 複数の適格なpayload variantを持つ名義直和 | 修復対象 | [固定正例01・03の裁定](https://github.com/wakairo/NewLang_Evidence/blob/57d12ed1268b1ea120cba72bbe1f6a389901ac91/cycle26_m/judgment/README.md) |
| §§14.5–6、26.10–12 | 同じDomain型を持つ二つの腕の型を検査し、実行する腕のDomainを終了する | 修復対象 | [e2の初回 `P3-DEAD-DOMAIN`](https://github.com/wakairo/NewLang_Evidence/blob/670e20b610de4e2890e234fa75a28b5d4037e07c/advisor-probes/compiler-569d7452/controls/e2.nl) |
| §§18.1c、26.12、E4 | 保管先を空で一回置換し、その実旧値を返す直接関数 | 修復対象 | [固定正例06の裁定](https://github.com/wakairo/NewLang_Evidence/blob/57d12ed1268b1ea120cba72bbe1f6a389901ac91/cycle26_m/judgment/README.md) |
| §§27.5–9、34.9 | 同じ元を保つ所有者のループ運搬 | 完了 | [複数owner・各退出の独立実測](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8203863375) |
| §§27.5–9、34.9 | 位置間で別ownerを循環交換する自動証明 | 許容される精度拒否。役割を旗で選ぶ道あり | [pointer ownerの実測例](https://github.com/wakairo/NewLang_Evidence/blob/3d4b801bbbb5e1e46d486e55a5b5a5dc641ab279/cycle26_m/controls/cases/ptr_roles.pank) |
| §§18.1d–e、28.7、34.9 | 内側のループ、明記された別originの汎用相関、別コンパイル | Deferred | [現行規範](reference/NewLang_v0_spec.md#349-反復と制御の退出) |
| §§3.2、14.5–6、18.1a | #2201から継承した実root・grant・証拠の対応 | 保証根拠の追加確認。実移転の前後における貸出しと別worldの照合 | [残る独立確認 #2270](https://github.com/wakairo/NewLang_Compiler/issues/2270) |

合計は条項98行と追加11行のうち、完了99、修復7、未裁定errata 0、許容精度拒否1、Deferred 1、保証根拠不足1。旧条項の分母から外した `consume_array` はE7に記録している。この表の修復と保証根拠の不足が、基線で確認した締めまでの残件である。

#2201の旧12件は履歴上すべて `NOT_RUN`。通常sourceでは元のAllocation・Domain違いとEndRoot後の再貸出しを既存の境界対照で拒否する。`OneBacking` の実Allocation・全範囲rawが一緒に組み立つことは閉じた構造を照合する。実移転の前後における元・先の貸出しと、別worldの同じIDを組み合わせないことの独立確認を #2270 に残す。 [#2201の引継ぎ裁定](https://github.com/wakairo/NewLang_Compiler/issues/2201#issuecomment-7701074221) · [旧12件と残る責務の対応表](https://github.com/wakairo/NewLang_Evidence/blob/bc5bca80b37958a27685508bfea0459e34a65426/cycle26_m/judgment/2201-crosswalk.md)

### 第27回の開始時点の未達

基線は `c7881021ab61c7154c15f9a3f8b850da4ad28a8e`。第26回の109行のうち、既知Domainの終端、同じ所有者の包み返し、複数のpayloadを持つ名義直和の3行を完了へ移した。既に成功した単一の条件付き確保（09）と、既知条件での返却（11）を維持する。第27回は検査と生成の食い違いを独立した確認行に加え、**110行中、完了102、修復対象5、未裁定errata 0、許容精度1、Deferred 1、保証根拠不足1**から始める。 [第26回の採用後照合](https://github.com/wakairo/NewLang_Evidence/blob/2308b7597045fbe25edeaac224dba4ff9fc34132/cycle26/c-candidate-ledger/RESULT.md) · [第27回の固定対照](https://github.com/wakairo/NewLang_Evidence/tree/608e9dc2d49c54ebcb0364cfce885d2bd3e151ad/advisor-probes/compiler-c7881021)

| 残る行 | 確認する形 |
| --- | --- |
| 条件付き確保の一般化 §§13.5c、18.1a、26.1 | 未確定の所有者を同時に複数保持する10と、呼出し側で09の結果を直接 `match` する形。実際の各結果と所有者・後始末の対応を確認する。 |
| 受取拒否時の返却 §§18.1a、26.1、26.11 | 13の実行時条件で、返却辺では未消費の同じ所有者を返し、受取辺では先方が責務を終える。 |
| 保管場所からの取出し §18.1c、E4 | 06の直接関数が、保管先を空の値で一度置き換え、実際の旧値を返す。 |
| 旧§18.1cの正例 | 既知の空から到達しない `Held` の腕でも全体分解を型検査し、存在しない実payloadの来歴を要求しない。 |
| 通常CHECKとC17の判定の一致 §§8.4、26.11、34.8 | 条件を中継する固定原本はCHECK終了0、名前付きC17は `P13-JOIN-PRECISION` で終了3。原本の観測を保持し、確保失敗側も仕様を満たす正例で両入口と実際の各結果を照合する。13の修復と同じ原因でも、確認結果はこの行にも記録する。 [固定原本](https://github.com/wakairo/NewLang_Evidence/blob/608e9dc2d49c54ebcb0364cfce885d2bd3e151ad/advisor-probes/compiler-c7881021/check-accepts-c17-refuses.nl) · [両方の実行結果を許すMの正例と観測](https://github.com/wakairo/NewLang_Evidence/tree/1262dcebdb18302bdf9ef4147f77d9d3fcee59fc/cycle27_m) |
| 保証根拠の追加確認 §§14.5–6、18.1d–e、34.2–34.3 | 固定した通常carrierはloan内で移転を拒否し、終了後に成功した。二つの到達辺でactual・formal・resultの来歴を独立照合した。拒否時の非公開の元の状態と、公開前の呼出し結果認証全体は保留。 [Fの固定対照と残件](https://github.com/wakairo/NewLang_Compiler/issues/2270#issuecomment-8210421182) |

### 第27回の候補で照合した範囲

固定した修復の5行を通常CHECKと名前付きC17で確認した。13は通常の実行時条件で、受け取る腕で元を一度処理し、拒否する腕で同じ元を返す。入口差の原本は両入口が成功し、実行結果の照合には、確保の成否に応じて83と9を期待するMの対照を使った。06、09・10、旧§18.1cにも別の対照があり、実保管場所の旧値、発行済みの各所有者の責務、到達しない腕の型検査を確認した。 [固定入力とMの裁定](https://github.com/wakairo/NewLang_Evidence/tree/1262dcebdb18302bdf9ef4147f77d9d3fcee59fc/cycle27_m)

18組の固定対照は `ptr` 側18/18、`HeapArray` 側17/18で、両側が版内の17組は両形式とも17/17。15の `HeapArray` 側は既存のDeferred。独立Fが示した直接MATCHの片腕だけがReturnする別対照は、終了腕を関数退出として照合し、唯一の通常腕からMATCH後へ進めることで受理する。実確保の成功時は元領域を一度解放し、確保失敗時は空腕が通常の値を返す。追加対照は固定18組の集計と分けて記録した。 [Fの原本](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8210699313) · [Mの裁定と先行候補での再現](https://github.com/wakairo/NewLang_Evidence/blob/9c9581d66e2711dcf87f58f6e26dd9ed2c8d765e/cycle27_m/supplement/README.md)

### 第29回の開始時点に追加した修復対象

固定main `4b8cfdd806ef7efa5b803a83b4ad0ef4301286eb`。以下の公開9例を、現行Minus 0.7の通常入口で修復すべき事例として登録する。A2・B4は本体を使える同一単位での下限に含む。 [所有直和のM裁定](https://github.com/wakairo/NewLang_Evidence/blob/9b8037435f46e76c42dfb61a6a8acc29c562afbf/cycle28_m/README.md) · [A2・B4のM裁定](https://github.com/wakairo/NewLang_Evidence/blob/9b8037435f46e76c42dfb61a6a8acc29c562afbf/cycle28_m/SUMMARY-FLOOR.md)

| 公開原本 | 仕様上必要な処理 | 基線の先頭診断 | 基線の判定 |
| --- | --- | --- | --- |
| [h07](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/held-out/own/h07_two_failure_kinds.nl) | Copyの失敗理由、確保失敗、実ownerの別直和への移転 | `RESULT-MATCH-CONTINUATION` | 修復対象 |
| [m3](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/held-out/own/m3_rewrap_relay.nl) | 同じ実payloadを同じ名義直和に詰め直して返す | `TRANSPORT-DEFINITION-PROFILE` | 修復対象 |
| [m4](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/held-out/own/m4_convert_sum.nl) | 同じ実payloadを別名義直和に詰め直して返す | `P8-SIGNATURE-PRECISION` | 修復対象 |
| [m1](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/held-out/own/m1_two_params_close_both.nl) | 二つの独立した所有直和の引数を各実元のもとで終了 | `P8-SIGNATURE-PRECISION` | 修復対象 |
| [h09](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/held-out/own/h09_choose_one_close_other.nl) | 通常tailのlexical IFで一方の実ownerを終了し、残るwhole値を返す | `P8-SIGNATURE-PRECISION` | 修復対象 |
| [h06](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/held-out/own/h06_loop_return_on_failure.nl) | 単一active loopのMATCH失敗腕から関数を退出 | `CUSTODY-MATCH-CONTINUATION` | 修復対象 |
| [h17](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/held-out/own/h17_loop_break_on_failure.nl) | 単一active loopのMATCH失敗腕からループを退出 | `CUSTODY-MATCH-CONTINUATION` | 修復対象 |
| [A2](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/summaries/A2_param_known.nl) | 既知のCopy条件と選択したHeapArrayの長さを対応させる | `SPAN-ELEMENT-BOUNDS` | 修復対象 |
| [B4](https://github.com/wakairo/NewLang_Evidence/blob/75054a6e84854054a91eb7cb97f6f9033a369ffb/advisor-probes/compiler-0a4864c9/summaries/B4_len_if_ok.nl) | 同じ結果にある成功フラグと新旧HeapArrayの長さを対応させる | `SPAN-ELEMENT-BOUNDS` | 修復対象 |

第29回の候補は `m1` の固定形と、`h06`・`h17` の単一ループの退出を検査・生成・実行で照合する。二つの所有引数に普通のCopy積の結果を組み合わせた追加の開発用対照も、同じ退出責務の検査で照合する。固定の公開9例と独立Rの分母は当初のまま使う。 [追加のCopy積対照](https://github.com/wakairo/NewLang_Evidence/tree/d840e66a4e5b9f256e387f26b43e4cfabb969549/cycle29/c/ledger/public-extensions)

### 版を締める時点と独立試験

完成判定には、対象の仕様本文・errata・採用tree・判定日を記録する。通常入口での必須処理に対する既知の未解決反例と、重大な保証根拠の不足をそれぞれ0にし、独立審査と同じ採用treeのCIを確認する。重大な不足とは、現行版で提供する権限、寿命、状態、値の保証を成立させる経路で、不正な状態や結果を公開しない根拠が足りないものを指す。

固定回帰は過去の受理・拒否・実行を再検証する。上の公開9例は修復・一般化を進める開発用の集合とする。独立判定は、Mが裁定した所有直和の再梱包、二つの所有引数の独立終了、片方を返す普通のIF、MATCH腕からのbreak、同Return、Copy選択と長さ、成功フラグと長さの7系統で、Rが新作の正例1・負例1ずつを先に固定する。CHECK、名前付きC17、正例の必要なnativeと成功・失敗の経路、負例の理由と出力保全を照合する。失敗した系統を修復したら、新規原本で同じ規模を再判定する。仕様の下限外と精度許容を理由付きで記録し、判定後の有効な反例は版の保証記録に追加する。

### 第31回の基線と追加判定

実main `677dd17f97d34cbd6e2dc51e4d7571594906e103`、tree `0f08e1c4a8bc2ce56892aa6b72dbb6820a3b33f2` を基線にする。第29回の公開9行は #2650・#2651で修復し、第30回の公開台帳で各値・責務・退出を照合した。第30回に単一所有者の終了、Copy直和の返却、a10の未消費実引数の返却、i1・i2・i5の入れ子MATCHからの退出を採用した。#2270は同じ採用treeの独立審査で、公開前認証と拒否後の元状態保全を照合した。旧#2201の12件は履歴の `NOT_RUN` とする。 [公開台帳](https://github.com/wakairo/NewLang_Evidence/blob/fc30485d86866b4a3d04a99201393733881df36d/cycle30/c/ledger/README.md) · [#2270の独立審査](https://github.com/wakairo/NewLang_Compiler/issues/2270#issuecomment-8220096010) · [第30回実mainの検証](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8224311570)

追加の版内判定には、分岐で選んだ実所有者の `let` 後の利用、関数結果への移転、入れ子IF、短絡条件、MATCH腕の結果と終了、単一active loopからの実所有者のReturnと同一元の運搬を含める。各到達辺について、選んだ実元、その元を運ぶ値、他方の責務の終了を、通常CHECKと名前付きC17の両方で確かめる。公開原本は開発用として使う。 [基線台帳](https://github.com/wakairo/NewLang_Evidence/blob/691062cafb36e10c87d8b4e02bebfe0c6cfc7e3f/cycle31/c/ledger/BASELINE.md) · [公開入力の規範裁定](https://github.com/wakairo/NewLang_Evidence/tree/c65caa4dee0d6f9a0b3f9856b2ce097d9f26042b/cycle31_m)

独立試験は新作正20・負4を `ptr` 系と `HeapArray` 系で半数ずつ事前に固定し、通常CHECKとC17生成、必要なnative経路、負例の理由と出力保全を照合する。旧正22、旧負5、第29回の旧7系統は同じ最終候補で別回帰とする。旧負5本が拒否されても、目的の規範まで到達した本数を別に記録する。版の宣言は固定treeの証拠と結び、採用後に見つかった版内反例は当該版の既知の不具合として追跡する。 [独立試験の事前固定](https://github.com/wakairo/NewLang_Compiler/issues/2557#issuecomment-8241723557)

### 第31回に確認した所有者の選択

採用した #2652 の実mainは `9f28497f0b37a52d7af1ddf74085bb57521ac3e1`、treeは `f2c2673a3668f1a3439213428634b4323179c8fb`。各到達辺で選ばれた元と他方の終端を確かめる。同じ規則で、束縛してからの利用、関数からの返却、入れ子IF、MATCH腕、単一active loopの退出を照合した。現行§5.2/A12の優先順位により受理されるk01–03は、この版が追加した構文として旧E2の分母から区分する。 [採用記録](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8242953480) · [固定台帳](https://github.com/wakairo/NewLang_Evidence/blob/9608d9f5aa804edc5dc6df5fd170324679b81ffb/cycle31_m/VERDICT.md)

選んだ元の直接フィールドと実長さ、短絡右項が一時領域を閉じた後の元と後続処理は、#2653・#2654・#2655の公開原本で照合する。無責務の戻りタグが複数ある場合は、タグごとの値と実所有者の終端を別々に確認する。版の判定は、同じ最終treeでの独立審査と実行結果に結ぶ。 [公開原本とC17の裁定](https://github.com/wakairo/NewLang_Compiler/issues/2655#issuecomment-8243245126)

旧負例5本のうち1本は、実AllocationとStorageのBackingRegionが異なるため、狙った検査に達する前に正しい理由で拒否される。この行は拒否と出力保全には数え、目的規範まで到達した行には数えない。旧7系統の内訳はptr 1・HeapArray 6で、両入口、厳格C17、通常・確保失敗の20実行を系統ごとに記録する。 [隔離回帰の手順と中間集計](https://github.com/wakairo/NewLang_Evidence/tree/71b1868426e89deb57ca37770731d8865dc1e257/cycle31/c/ledger/integration-d9d37da)

### 第31回の完了判定後に判明した既知の不具合

Pank Minus 0.7のコンパイラ完成タグ `compiler-minus-0.7`（実main `e32956140c001e4dcfa0234479d8ddaab4a70ba9`）には、実行時に決まる条件で選んだ `ptr` 所有者の由来を合流後に保持できず、§18.1e・§34.2等の下限に入る形を拒否する例がある。条件中の補助関数呼出しの位置や、選択関数をループから呼んだときに挙動が変わる。通常CHECKが受理し、C17生成が拒否する例もある。助言役の公開14対照では、`HeapArray` が14/14、`ptr` が0/14で、`ptr` の4件に入口差があった。第31回の独立24件は当時の出題軸での結果として保全する。第32回は実行時の条件の由来とループ呼出しを別に集計する。 [既知不具合 #2657](https://github.com/wakairo/NewLang_Compiler/issues/2657) · [公開観測原本](https://github.com/wakairo/NewLang_Evidence/tree/acbe556e92a86a170172242c49b6c2cc7a7bcfcc/advisor-probes/compiler-e3295614) · [完成判定の固定記録](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-8244880418)

### 三つの完成の評価

| 評価 | 判定に使う観測 |
| --- | --- |
| 既知の適合不足の解消 | 台帳の修復・未裁定errata・保証根拠不足が0行。 |
| 仕様内の自然な組合せ | 同じ要求で所有者の型だけを替えた固定対照で評価する。18組の生の結果、両方が版内の組、`ptr`側が版内の片側対照を記録する。普通のソースで仕様が要求する組合せを実行まで確認する。 |
| 実用規模での利用 | 独立した利用例で、要求、失敗経路、保守・再監査で必要だった作業を記録する。 |

Minus 0.7の締めは、既知の適合不足と、仕様内の組合せの両方で判定する。実用規模の結果と、本体を遮断したときの受理率は別の指標として版ごとに記録する。 この基線では、公開550本のうち通常受理421本、呼出し先の本体を遮断した定義検査で十分だったもの411本。観測器の有無による通常判定・先頭診断の差は0。 [固定入力と本体非参照の観測](https://github.com/wakairo/NewLang_Evidence/blob/71785eae2952a53df18a819a1ad795090f206c99/cycle27/c-body-observer/RESULT.md)

固定18組は、`ptr`・`Allocation`・`LifetimeDomain` 側がすべて版内。15番の `HeapArray` 側だけは、§§3.2c、26.26a で直和全体の貸出し・置換が既に Deferred とされる。生の18組の判定、両側が版内の17組、`ptr`側の版内18本をそれぞれ保持する。 [Mの行別裁定](https://github.com/wakairo/NewLang_Evidence/blob/1262dcebdb18302bdf9ef4147f77d9d3fcee59fc/cycle27_m/pair-scope.tsv)

### 残存する保証上の不確実性

| 項目 | 得られた根拠 | 残る不確実性 | 確認状態 |
| --- | --- | --- | --- |
| [#2270の通常carrier](https://github.com/wakairo/NewLang_Compiler/issues/2270#issuecomment-8220886622) | 第29回の通常結果、実world付き結果、早期退出の3行に加え、第30回の固定treeで公開前に実結果と退出を照合することを確認した。独立Fは固定16本の10受理・6拒否と出力保全、別腕・独立履歴の交差拒否を確認した。 | 旧 #2201 の12件は履歴上の `NOT_RUN`。 | #2270の固定対象は完了。 [第30回の独立審査](https://github.com/wakairo/NewLang_Compiler/issues/2270#issuecomment-8220096010) |
| [#2628の特殊ループ](https://github.com/wakairo/NewLang_Compiler/issues/2628) | 固定版では特殊経路を通常の要約判定より前に除外する守りを実装で照合した。公開対照で該当経路への到達は0件。 | 一般の到達不能の証明、取消し条件を単独で識別する対照、先行する守りを変えたときの性質。 | 現行の守りが維持される固定版では重大な不足に数えず、未確認として追跡する。 [第29回M裁定](https://github.com/wakairo/NewLang_Evidence/blob/3668e5748d06c098c2b37d4f340c00adc39ef260/cycle29_m/VERDICT.md) |

この一覧は適合台帳の行数から独立に残す。使用の前提は [Pankの検査と責任の境界](NewLang_Guarantees.md) を参照。

### 下限と本体参照を分ける

[§34.8とE8](reference/NewLang_Minus_0_7_Errata.md#errata) により、非循環の既知のPank直接呼出しは、同じ意味的コンパイル単位の本体を利用できる通常検査で下限を判定する。十分な要約で同じ判定を得ることもできる。循環の引数・結果・効果・重なりの保守的条件は§34.8に従う。

§§28.8–9に沿って、本体を使う検査では、呼出し側が依存する事実を、実引数・別名の前提、各退出と結果に相対化して記録する。具体例は、戻り値の値と範囲、参照先の元と場所、書込み範囲、ownerの生成・移転・終了、結果tagと出口の相関である。関数内の束縛名、検査時に発行した内部ID、本体の展開手順は呼出し側の契約にしない。

本体なしの入口を採用する際は、同じ観測に必要な事実を表せることを先に確認する。通常の本体付き入力を基準とし、本体を遮断して同等な契約又は検証済み要約を与えた場合は、下限の受理、必要なC17実行、実値と効果を比較する。根拠を減らすか、別の引数・場所・権限・退出に対応させた対照では、根拠なしで受理せず診断と出力保全を確認する。本体の実装を差し替える対照では、同じ実引数・別名の条件で新しい前提を満たし、従来依存した効果の制約と各退出の保証が従うときに、従来の証明を再利用できることを確認する。循環の保守的判定も別に照合する。任意の本体の要約生成、要約の形式、別コンパイルの入口は後の版の選択に委ねる。

旧分類の19定義は、固定した元6本の通常CHECKがすべて成功した。本体なしの入口に移す際の互換性確認として19定義と最初に不足した事実を保持する。現在の下限表では、上の条項・追加行に重ねて数えない。 [19件の個票と根拠](https://github.com/wakairo/NewLang_Evidence/blob/57d12ed1268b1ea120cba72bbe1f6a389901ac91/cycle26_m/judgment/lower-bound-19.tsv) [本体参照を止めた固定観測](https://github.com/wakairo/NewLang_Evidence/blob/670e20b610de4e2890e234fa75a28b5d4037e07c/advisor-probes/compiler-569d7452/results/needs-body.txt)

| 仕様の節 | ソースと定義 | 件数 | 行き先 |
| --- | --- | ---: | --- |
| §§34.7–8 | G07の `reserve_saved`、`reserve_lines`、`reserve_text`、`count_matches`、`replace_all` | 5 | 通常検査で適合。返る定数と、下流のguard・算術に使う値域の事実を伝える。 |
| §§34.7–8 | V07の `reserve_saved`、`reserve_lines`、`reserve_text`、`count_matches`、`replace_all` | 5 | 通常検査で適合。G07の変更後の対照として、契約の更新時にも値域がつながるかを確認する。 |
| §34.8 | L3の `compile`、`parse_primary`、`parse_product`、`parse_sum` | 4 | 通常検査で適合。引数・結果の型と、書込み・引数の重なりに関する保守的判定を照合する。循環による結果関係の自動導出は下限外。 |
| §§25.11、34.6、34.8 | S24の `encode`、`decode`、`main` | 3 | 通常検査で適合。引数と同じspanに相対化した範囲・byteの事実、書込み後に保つ事実を伝える。 |
| §§31、34.8 | C01の `go_byte` | 1 | 通常検査で適合。C宣言の型、mode、境界で許す読書きの範囲を照合する。 |
| §§16.3、18.1a、34.5、34.8 | S20の `linked_pair` | 1 | 通常検査で適合。元の実参照・fieldと `ref` の対応、貸出しの範囲と失効条件を伝える。 |

<a id="第一束の解析拡張と観測"></a>

## raw bytes と範囲の観測

[v0 の解析の下限](reference/NewLang_v0_spec.md#341-第一束の-v0-解析能力) から、下表の順で検討する。拡張を採用する場合は証拠の出所・対応先・失効条件を定め、ordinary safe な検査で引き受けられる範囲を広げる。将来案の実装状況は未計測。

| 規則 | 拡張の順と必要な証拠 | 代表観測の設計 |
| --- | --- | --- |
| raw scalar と raw copy | 一意に定まる範囲のsnapshot転送を下限とし、まず一意に定まらないが範囲が分かる場合への区間転送を広げる。次に直接呼出しの read/write 要約、続いて明示した prefix の loop invariant を加える。証拠は backing、current claim、対象範囲、Defined の出所と失効に結び付ける。 | 同じ値の別束縛の offset で write と read を結ぶ。同一 claim の重なりと二つの独立 backing 間の転送を照合し、Unspecified のまま転送された byte の scalar read と、claim 変更後の古い範囲証明を負例にする。 |
| 固定 Array 由来 scoped span | まず subspan 合成の長さ・範囲と同じ value fact を伝える。次に direct-known call と loop の範囲要約。source Array、実 projection、scope、mode と範囲の証拠を参照する。 | live な外側の貸出を内側の分岐で使い、合法な要素変更・範囲の使用・scope 終了を含める。bounds、mode の強化、逃避、空範囲での要素アクセスを負例にする。 |

<a id="第二束の解析拡張と観測"></a>

## 全体値の移転と退出の観測

[v0 の解析の下限](reference/NewLang_v0_spec.md#342-第二束の-v0-解析能力) に対し、まず同じ元の package を有限の lexical transfer と透明 relay で追う。証拠は actual／formal／result、元の Allocation・BackingRegion・Storage claim 又は live root と Domain、移転元・先の place と依存関係を対応づける。次に既存の raw grant 選択 helper の実 call と明示解放の edge 要約を合成し、各結果と cleanup／caller-visible memory の相関を保つ。範囲を広げるときは、まずこの選択 helper の効果を越える known-direct call の相対効果と出口要約、次に distinct live root／MATCH の相関、最後に loop invariant の形を検討する。各拡張で対応する正負と証拠の失効を検証する。

| 観点 | 全体値の代表観測の候補 |
| --- | --- |
| 規則単体 | 元の full raw grant 又は live root の whole move、各枝の tail／Return、元の権限と旧 place の終了を照合する。 |
| 規則の合成 | 三回以上の再束縛と透明 direct relay を組み合わせる。live な外側の束縛を内側の IF で使い、別名の Copy の選択値、片腕 Return と他腕の正常継続、変化した責務を組み合わせる。 |
| 安全性 | use-after-consume、部分取り出し、別 origin・別 edge の権限、live loan と scope 逃避、可用性不一致、責務の消失・重複を拒否する。相関を証明できない安全な入力の保守的拒否は別に記録する。 |
| 利用可能性 | 独立作者の通常 source で、既存の live-root の同一元への分岐と、成功した異なる raw grants の選択、最初または後続 allocation の失敗を観測する。真の result と release を CHECK、必要な真正な証拠、C17/native の別の層で記録する。 |

[旧 Draft の固定例](https://github.com/wakairo/NewLang_Compiler/blob/spec-v0-draft17.50/docs/reference/NewLang_v0_spec.md#L7481-L7596) は T08–T12 と、二つの raw grant の選択・0／1／2 解放の比較元。候補の代表 source と oracle の固定・実測は未実施。

<a id="第三束の解析拡張と観測"></a>

## backing・型付き寿命・貸出の観測

[§34.3](reference/NewLang_v0_spec.md#343-第三束の-v0-解析能力) の下限では、実 success binder の元と target layout を slot と root の開始・終了・回収に結びつける。各 loan は元の incarnation、Domain、scope、mode とその終了点を証拠に持つ。最初に lexical scope と Copy 別束縛を追い、次に finite な分岐と nested loan で memory と依存の退出を照合する。その後、relative な direct-call の貸出・各出口の要約、loop invariant、選択された範囲付き貸出の証拠を順に検討する。差し替え可能な allocator や外部 backing にはその発行境界の別証拠を要する。

| 観点 | 型付き寿命の観測候補 |
| --- | --- |
| 規則単体 | 異なる既存の完成型で正しい型・サイズ・整列の ordinary grant と、実 value と同じ元の解放を照合する。リンクを持つ型にも同じ契約を適用する。 |
| 規則の合成 | live outer binder と nested loan、同じ Copy ptr の別束縛、write 後の正常結果、独立した複数の成功と後続失敗を組み合わせる。選んだ Domain 粒度と適法な解放の順を変えても元の責務が合うことを確認する。 |
| 安全性 | wrong layout／A／D、live slot／root、EndRoot 後の ptr と同じ場所での fresh incarnation、scope 逃避、ordinary write による終了、Option の責務の破棄・重複を拒否する。 |
| 利用可能性 | 独立作者による allocation→開始→貸出→終了→解放と、失敗前の権限を明示的に処理する通常の source を、CHECK、真正な証拠、C17/native に分けて観測する。 |

この候補の独立 source／oracle と compiler 実測は未固定。

<a id="第四束の解析拡張と観測"></a>

## 直和型と payload の観測

[§34.4](reference/NewLang_v0_spec.md#344-第四束の-v0-解析能力) では、型・variant・実 payload と、whole value または parent place／incarnation・actual payload occurrence・貸出を対応づける。dependent な payload capability が生きる期間を、通常の lexical scope・実 edge・direct-call の相対効果に結びつける。最初に型ごとの完結と lexical match、次に同じ親への alias と入れ子の occurrence、次に分岐と caller-visible state change を合成する。今後の拡張では、明示仕様に採用した型引数と実 substitution の layout・property、より強い alias／call の preservation、loop をまたぐ occurrence の失効を順に扱う。

| 観点 | 直和型の観測候補 |
| --- | --- |
| 規則単体 | payloadless と unary payload の普通の構築・網羅的な match、異なる名義型や同じ payload 型の別 variant を区別する。 |
| 規則の合成 | 既存の complete product と concrete sum を payload として使い、whole by-value call・入れ子の borrowed match・live outer loan・同値な Copy 別束縛・状態変更の流れを組み合わせる。実 Domain を移す arm と空 branch の責務を照合する。 |
| 安全性 | wrong nominal、未完／循環／重複、missing／duplicate arm、消費時の non-Discardable `_`、read mode の強化、live payload ref がある親への同一 variant replacement、loan escape を拒否する。payload-only update と借用 `_` の正例も観測する。 |
| 利用可能性 | 利用者が宣言する通常の unit で、独立作者が構築・値渡し・match・更新・失敗責務を使う。実 variant と値・状態・各出口を CHECK、真正な証拠、C17／native に分けて観測する。 |

上記は source 契約に対する観測案。独立 source／oracle と compiler 実測は未固定。

<a id="第6ステップの解析拡張と観測"></a>

## 固定フィールド・リンク・保管の観測

[§34.5](reference/NewLang_v0_spec.md#345-第6ステップの-v0-解析能力) の下限では、先に exact field identity と mode、現実の各 root／Domain／BackingRegion、実 old value を証明する。次に各 call の argument と Change／Reset、返された package、各正常出口の元の cleanup を同じ reaching world で対応づける。次段を選ぶ場合は、多数の可変 state をまたぐ relative effect／alias 要約、次に明示した loop invariant と current occurrence の更新を検討する。その時も library の membership と実メモリの安全性を区別する。

| 観点 | 代表観測 |
| --- | --- |
| 規則単体 | finite recursive pointer product の完結と distinct sibling、mode を保つ actual child、same-type whole replace の実旧値を観測する。 |
| 規則の合成 | 実 root と Domain の違う複数の成功と途中失敗、同じ writer に渡す二つの actual ref と実旧値、outer scope と Copy ptr の別束縛、carrier／sum に移した責務の caller 側処理を組み合わせる。 |
| 安全性 | 独立した権限の取り違え、by-value cycle、終了済み root に対する再貸出、old payload occurrence に依存する live ref と Change、non-Discardable payload の破棄を拒否する。生きている非メンバーの違反は別の library policy として記録する。 |
| 利用可能性 | 型名・フィールドラベル・ノード数に依存しない独立 source で固定 field link と caller の所有権の受渡しを観測する。普通の保管先へ移して displaced value を全 variant に分ける。author-qualified read は実 access などを保ったまま特定の前提だけに印が付き、write・EndRoot・scope に権限が漏れないことを照合する。 |

旧 witness と現行の対応は DI-039 と DI-042 に残す。今回の一般化した source の compiler 実測と独立 oracle は未固定。

<a id="第7ステップの解析拡張と観測"></a>

## 固定領域の公開操作の観測

[§34.6](reference/NewLang_v0_spec.md#346-固定領域の公開操作と-v0-の境界) の選択に従い、actual claim と bounds、実際の書込み・読み取り、fixed Array の root・index と scope、Array 全体の受渡しと各 invocation の正常出口をソースから対応づける。常に同じ取得元・境界・実 current package で照合する。一般の alias／range solver、runtime shadow bitmap、汎用 callable 機構は前提にしない。

| 観点 | 代表観測 |
| --- | --- |
| raw 操作 | 同じ claim で write 後の Defined read と overlapping copy、独立した claim 間の copy、両端の zero-count を確認する。未定義 byte の scalar read、範囲外・権限不足、別 claim の Defined／bounds の流用を拒否する。raw local の whole replace を使う置換前の fact の誤用は checker／validator の対照とする。未定義状態が移った場合も独立 oracle の対象とし、未定義の native read は実行しない。 |
| 固定 Array と span | 複数の Some を含む固定 Array、実 span、計算した index、書込後の同じ child の状態、終端空範囲を確認する。逆の mode conversion、scope escape、範囲外、固定 child の単独終了を拒否する。 |
| 全体消費 | 構成可能な正例で Copy 入力が usable なまま、要素の順と invocation 回数を観測する。非 Copy 要素の元の責務、不正 discard、N=0、scope escape、捕獲した外側の affine availability は、適格な producer がある範囲を通常 CLI で、残りを意味条件と既存 checker/validator の証拠で照合する。未対応の構成を native PASS に数えない。 |

旧固定例・新しい組合せ・方式固有の未実行を区別して記録する。新しい正負の source と oracle は独立に固定してから実測する。

## 数値と値の流れ

[§34.7](reference/NewLang_v0_spec.md#347-数値と値の事実の解析能力) の下限は、型・定数・明示比較による事実を、実に同じ評価済み値の Copy と到達する辺へ運ぶこと。直接 call の要約でこの値の対応を保つところから拡張し、次に guard から得た値域の合成、最後に明示された loop 上の条件を検討する。どの値・到達辺に基づく fact かと、値の置換・効果で失効する条件を証拠に含める。target 側の値域と演算の対応を別に照合する。

| 観点 | 代表観測 |
| --- | --- |
| 規則単体 | 型付き literal、同型 `iN`／`uN`／`usize` の比較と二項算術、範囲内の値保持変換、符号付き商と余り、modular wrap、許された固定幅の shift。正しく定義される `MIN % -1` の結果0は、C17 で未定義の演算を評価せずに観測する。 |
| 規則の合成 | 非ゼロを確かめた除数を別の不変 Copy 束縛から使う。live な外側の束縛を内側で読み、商の実値を通常の直接引数に渡す。変更された place の旧 fact と、新しい実値を別に確かめる。 |
| 安全性 | 0 除算、`MIN / -1`、overflow、範囲外の変換、shift の上限、到達辺の一つだけにある事実の誤用を拒否する。証明精度の不足は意味上の違反と区別する。 |
| 利用可能性 | 独立 source で合法な組合せを通常 CLI から CHECK、必要な checked evidence、厳格 C17/native まで追う。過去の同じ束縛の成功を、別束縛や直接引数の成功に繰り上げない。 |

## 通常の source と組合せの観測

| 規則 | 規則単体 | 規則の合成 | 安全性 | 利用可能性 |
| --- | --- | --- | --- | --- |
| [§34.8 ブロックと通常の関数](reference/NewLang_v0_spec.md#348-ブロックと通常の関数) | 記述順、後方宣言の call、tail と return | live outer と別 Copy を入れ子の IF／MATCH で使い、片腕 Return と継続側の状態変更を照合 | wrong type、affine の二重消費、終了 scope の escape を拒否。同じ actual の alias と独立した actual の効果を区別 | ordinary CLI で実際の各退出の値・状態を確認 |
| [§34.9 反復と制御の退出](reference/NewLang_v0_spec.md#349-反復と制御の退出) | 型の合う carry、複数 continue、break と return の分離 | 一つの active loop に既存の call と制御を組み合わせ、後退辺の状態と数回後の退出を照合 | later iteration で不成立の条件、型・個数不一致、外側 availability 不一致、iteration-local escape を拒否 | 停止する正例を strict C17/native で照合。正常退出のない例は CHECK と制御の証拠を確認 |
| [§34.10 名義型の完結と明示適用](reference/NewLang_v0_spec.md#3410-名義型の完結と明示適用) | 同じ型の reuse、同幅別型、幅の異なる usize | 明示適用の複数元値を別の積、scope、普通の値渡しへ流す | 別 nominal の pattern、wrong arity、未使用の不完全定義を拒否 | 普通の CLI で実 field と幅を切り詰めない値を照合 |
| [§34.11 固定 Array と非逃避の反復処理](reference/NewLang_v0_spec.md#3411-固定-array-と非逃避の反復処理) | 実初期化順、元 Copy の可用性（ `consume_array` は Deferred。errata E7） | outer Copy alias と状態変化・実要素の使用を組み合わせる | escape を区別 | 選んだ producer の普通の source を実行する。producer がない場合は capability の意味条件を独立して照合 |
| §§5.6、6、21.8 名前と型の解決 | `true`／`false`、core 整数型、`byte` が、周囲の宣言に依存せず同じ意味になる | field／variant の label と同じ綴りの局所名を、同じ関数で使う。label は実型で解決する | 普通の字句 namespace へ導入できない名前の宣言を拒否 | 名前だけを変えた通常の source で、判定と結果が変わらない |
| §§7.4、8.4、27.4 短絡評価と直接呼出し | `&&`／`\|\|` の各項に、比較、literal、束縛、field の読出し、直接呼出しを置く。左から一度ずつ評価する | 前の項で確かめた事実を後の項の評価に使う。論理式を `if` の条件、`let`、結果に置く | 評価しない項の型の誤り、一部の到達辺で成り立たない前提、`&&` と `\|\|` の混在を拒否 | 評価された辺だけで、呼出しの効果と回数を native で照合 |
| §§18.1、25.2b、25.9、34.6 固定 Array の通常の値 | 公開構築、local、全体 Copy、値の引数と結果 | Copy した後に片方の要素を変え、貸出から span を取り、関数を越えて渡す | 要素数・型の不一致、範囲外、貸出の scope からの逃避を拒否 | 別々の Array の実値と span の範囲を native で照合 |
| [§34.12 型・値・状態の共通操作](reference/NewLang_v0_spec.md#3412-型値状態の共通操作) | 型・値・評価順、実 old value と place | 更新の前後で同一 child と sibling、実配置と Copy 別束縛を比較する | 不正な利用、重なる依存、mode や lifetime の違反を拒否 | 選択済み source と target で実値と no-output を照合 |

§§34.1、34.7、34.12 の `assert(P)` は選択済みの比較・論理・literal・局所 Copy 値で観測する。同じ実 operand の除数・範囲・添字の真の前提、check mode の false 診断 trap、assume mode の真の入力での同じ結果を区別する。assume mode の false は実行しない。表現の異なる同じ Copy 値で前提が保持される場合と、alias による更新後に古い memory version の前提を使えない場合を対照にする。checked evidence では assertion の由来を照合し、権限・解放・scope・Defined・EndRoot の検査が依然として必要なことを対照にする。

§17.4 の `read`、`replace`、`store`、`swap` は、§34.12 で同じ ordinary ref の条件を使って観測する。Copy と依存、実旧値の返却、旧値を返さない Discardable な置換、同じ place の no-op と異なる place の交換を区別する。旧値・新値・scope に surviving conflict がある場合と、place の lifetime が続く場合を照合する。§13.8 の排他的 read loan は実 `LifetimeDomain` の局所束縛の正例と、暗黙 Domain を指名できない負例を対応づける。

§34.12 の `take` では実旧値・元の範囲に対応する空 slot の両方と後続の解放を確認する。間違った arity・順序、片方だけの部分的な受取り、競合と Domain の不一致を、それぞれの実証拠／診断層で確認する。

### 仕様全体との対応

- §§3、9–17、23 は backing、layout、寿命、投影、値の移転、更新を §§34.1–3、34.5、34.10、34.12 で観測する。§15 の動的 claim は Deferred。一般の FFI、並行性、利用者定義 allocator の公開拡張を必要としない。
- §§4–8 は §§34.1、34.7、34.12 で型・値・評価順を観測する。§8.2・§8.4 の author obligation と §20 の ordinary-safe caller の責任は §§34.3、34.5、34.12 で確認する。一般の requires function は Deferred。
- §§18–19、26–28 は §§34.2、34.4–5、34.8–12 で通常の関数・sum・制御と実証拠まで照合する。nested loop の production、一般の callable や module／separate compilation は Deferred。
- §§21–22 の選択済み名義型と core operation は §§34.3–4、34.10–11 で照合する。generic 関数、追加の型式、汎用コンテナの surface、dependent lookup は完成分母に入れない。
- §§24–25 の raw／Array／span の選択は §§34.1、34.6、34.11–12。§§29–33 の failure、UB、対象の範囲は各行の正負、no-output、資源失敗時の証拠に適用する。C interoperability・concurrency の将来規則は Deferred。§§1–2 と §35 は目的と完成判定の関係を定める。

## 凍結後の観測の引継ぎ

独立作者は確定した commit／tag と公開規則を参照して入力と期待を先に固定する。各行は扱う規則、正負の入力と期待する実値・状態・出口又は拒否理由、最初に止まった層、証拠を対応づける。到達は「届く」「仕様どおり拒否」「未実装の拒否」「C17 未対応」の四区分とする。未実行には実測分類を付けず、未観測の層を示す。§34.1–12 の各範囲を、上記の観測表から使う。既存の固定例は規則と実績の校正に使い、新規独立例の結果や範囲外の操作と混ぜない。#2235 の別 Copy 除数は選択した解析下限の未実装。#2255 の timeout 変更は原因確定までの暫定措置であり、CI 環境の観測として追跡する。採用時は規範本文、Ledger、完成観測を含む同じ tree を照合する。性能・資源・旧設計に関する観測項目は固定資料に残す。 [旧観測一覧](https://github.com/wakairo/NewLang_Compiler/blob/70b66f4c0155a8606d9e101597244a3dbbb38378/docs/reference/NewLang_v0_spec.md#L9301-L9394)

## 過去の観測と追加保証

- [第19回 #2236](https://github.com/wakairo/NewLang_Compiler/pull/2236) では同じ束縛の除数と二種類の分子が通った。[独立 F](https://github.com/wakairo/NewLang_Compiler/issues/2235#issuecomment-7685603500) の別 Copy 束縛では CHECK 3、商を直接 replace の引数とした例では CHECK 0／C17 4 だった。縮約前の実測として保全し、別束縛と制御・状態の交差が完成観測に必要であることの校正に使う。新たに選んだ解析下限は上の数値の表に示す。過去の結果はそのときの観測のまま保持する。
- [#2201](https://github.com/wakairo/NewLang_Compiler/issues/2201) の12件はすべて NOT_RUN として保持する。Deferred に対応する実装や旧ガードを整理するときに、F/T が対象機構の残存を確認する。残る機構では、型表現や閉じた正規構築経路で誤状態が成立しないという構造的な根拠を、独立に照合する。内部状態が生じ得て既存の独立検証で責務を確認できない箇所は、専用の内部検証基盤を用意するか、別の独立した保証手段を選ぶ。根拠が揃うまでは対象を未保証とし、通常 CLI の負例はそこで観測した範囲の証拠として扱う。


### #2201 の旧固定観測の扱い

旧 producer の `wrong_head_link` と特別な adopter の `occupied_sink`／`unknown_sink` は、その形固有の拒否を現行の分母から外す。旧 LiveTail issuer の三つの relay 入力も exact fixture のまま現行の分母へ移さない。実 ptr・Allocation・Domain の相関は ordinary carrier と直接 call の検証で維持する。 `wrong_root`／`stale_root`／`conflicting_loan` と `wrong_raw_range`／`foreign_world`／`partial_issue` は、現行の実 root・grant・証拠の責務に照合する。source から表現できるものは独立 source、内部だけの条件は型・閉じた発行経路の点検、又は既存の checker／validator を使う。元の12件は履歴上 `NOT_RUN`。 [固定入力一覧](https://github.com/wakairo/NewLang_Compiler/blob/3ea9bc3ee4fdb58bef9f80f38451399e6b7dd50b/tests/track_r/trial11/owned_oracle.json#L11-L24)
