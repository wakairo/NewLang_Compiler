# Compiler CI の選択と検証（Track T、#2453）

[Cの採用判定](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7997581368) に従い、同じ必須8件で通常 PR と全件（Full）を切り替える。最小化の対象は実行時間。試験数に上限を置かない。

## どの変更で何を走らせるか

[範囲の判定](../.github/ctest-shards/scope.py) は main への push と必須 workflow の手動実行を Full にする。PR でも次のいずれかなら Full。

- イベントに `ci-full` ラベルがある。ラベルは PR 更新前に付ける。ラベルの付与だけでは起動しない。
- `.github/` 以下に追加・変更・削除がある。改名は変更前と変更後の両方を見る。
- checkout した merge の親がイベントの base・head と一致しない、第一親との差分が空、または差分を取得・解釈できない。

Full は6構成の全 CTest 登録を実行する。通常 PR では src/ や CMake の変更を含め、[共通の選択処理](../ci/minimum/selection.py) で現在の登録から次を選ぶ。全構成のビルドと Clang の C 整形検査は常に行う。

|構成|通常 PR の CTest|
|---|---|
|GCC Debug|[固定した仕様の組・回帰](../ci/minimum/candidate.tsv)、現在の独立 R 登録、下記の自動選択|
|UBSan、ASan|それぞれの固定回帰と下記の自動選択|
|Clang、GCC Release|CLI の CHECK と LLVM C API|
|Production|LLVM なしで CLI の CHECK と nested_u8 の C17/native。既存の登録確認と実 CLI 起動も維持|

GCC Debug・UBSan・ASan は**各構成別に**次の和集合を追加する。重複は1回だけ実行し、依存先と fixture の準備・後始末も含めてから分割する。

1. [個別秒](../ci/minimum/seconds.tsv) が **0.2秒未満**の全登録。0.20秒ちょうどはこの条件に含めない。
2. 登録名が表にない、またはその構成に記録がない（`-`）全登録。追加した PR から実行する。
3. 変更した `tests/<名前>/` ごとに、登録名がその文字列で始まる全登録。時間にかかわらず選ぶ。
4. `corpus.tsv` で追加・削除・更新した行の `tests/<名前>/` も、3と同じに扱う。`tests/generated/<名前>/` は、その入力を作る試験の名前とする。

個別秒の出典は [#2454 の times.json](https://github.com/wakairo/NewLang_Evidence/tree/496ca3ac40c365d66821a099dd58fa3de2dbe6e5/archive/cycle6-ci-tiers)。短い登録は GCC 1,005件、UBSan 967件、ASan 759件。未収録の各12件だけ [#2461 の Full](https://github.com/wakairo/NewLang_Compiler/actions/runs/51347749226) で補った。新規登録は追加する PR では未計測のままにし、main の Full の実測を確認してから表を更新する。新規の検出対象・構成を明記し、長い試験のうち PR で継続するものは [matrix.py](../ci/minimum/matrix.py) に理由とともに残す。C の再判定で見逃した5件も GCC で固定した。

## CTest 以外の確認と受理変更

通常 PR と Full の両方で GCC Debug は短い仕様例と native の観測も実行する。追跡中の全 `.nl` は GCC Debug と ASan（a1）で各1回、終了コードと先頭診断を [corpus.tsv](../ci/minimum/corpus.tsv) と照合する。生成 C の値は別途 native で検査する。ASan の全入力は単独で計時する。採用時の3分の目安に対し手元では約62秒だった。照合には、長い試験が実行中に作る入力の代表 [tests/generated](../tests/generated) の405本を含む。

- **受理を広げる PR は公開前に手元で全件を実行する。** 各対象構成でビルドし、`ctest --test-dir <build> --output-on-failure` で選択をかけず、上記の追加検査も行う。新しい受理で従来の拒否試験が落ちても通常 PR では見えない場合がある（#2458 では27件）。
- 手元の全件実行は新しい出力先から始める。固定名の出力を作る試験があるので、前の試験出力を混ぜない。共有環境で全登録を実行する時は単独実行を選べる。並列実行で既定の時間上限に達した場合は、初回ログを保全し、同じ版と既定の上限で該当試験を単独で照合する。 [#2640の初回と再試験の記録](https://github.com/wakairo/NewLang_Evidence/tree/1cb72b66d233082b979235f40338f768f4442156/cycle25/p-owner-loops/domain-terminal-full)
- `corpus.tsv` の更新時は[手順](../ci/minimum/README.md#全入力の確認と手入れ)に従い、変更した行の数（追加・削除・既存行の更新）と理由を PR 本文に書く。受理や診断の変化を仕様と照合して審査する。既知の未実装は仕様上の期待を記述し、保留と成功を区別する。
- main の Full だけが検出した不具合は、最小の再現例を1つ通常 PR に追加し、発見した run、原因、追加した試験を修正 PR または関連 issue に記録する。

手元で全件を実行する場合は、固定版の全追跡ファイルをそろえる。`artifacts.integrity` は `docs/reference/INPUT_ARTIFACTS.json` の歴史版も読むため、sparse checkoutなら各参照先を別途確認する。ASan・UBSan・Productionの集約ログには、分割ごとの `cancelled`、`failure`、`skipped` と、成功した分割の証跡の欠落がそれぞれ出る。集約が成功するには、すべての分割が成功し、同じ計画の証跡が必要。 [第26回の取消と原ログ](https://github.com/wakairo/NewLang_Evidence/tree/cb17d0bd88d2878ca9968cca72a076783161e67a/archive/cycle26-t/superseded-before-2645)

手動での全件確認には同じ ref で compiler-ci と compiler-frontend-ci を両方起動する。必須外の [6構成の試行](../.github/workflows/compiler-trial.yml) は必須側が Full のときも通常 PR の選択を分割なしで計測する。早期 ASan・UBSan は着手判断にのみ使う。毎週日曜 04:23 UTC とリリース前の手動検査では p2429 の forms と random に対し各要求を単独で失敗させる場合と以後も失敗させる場合を全番号で照合する。

### p2429 の ASan 専用分割

[初版の ASan a2](https://github.com/wakairo/NewLang_Compiler/actions/runs/51294954972/job/158455253511) で p2429_allocations_rollback.unit が90秒でタイムアウトし、ローカルの ASan 単独実行でも再現した。ASan だけ旧1件を p2429_allocations_rollback_0.unit から _3.unit の4件に置き換えた。各90秒のまま、既存の p2119_owned の分割機能で番号を4で割った余りごとに検査する。他の構成は旧1件を維持する。分割用の .github/ctest-shards/seconds.tsv の4件の重みは #2452 の ASan 36.58秒の4分の1ずつである。

同一 GCC 14 Debug 非 PIE の作業用 probe で、malloc / calloc / realloc の失敗時に登録・CHECK の別、番号、ラッパーから main までの呼出し位置を記録し、旧1回と4回の和を重複込みで比較した。登録3,613点（904 + 903 × 3）、CHECK 1,452点（363 × 4）。5,065点すべてが1回ずつ同一経路を通り、番号を除く固有経路も双方1,080件。再試行、snapshot、診断条件、入力は同一で、番号の間引きはない。各分割の件数は CTest の詳細ログで確認できる。

## 検出力の確認

[対象の事前登録](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7985760959) と [対照の訂正](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7986154626)。隔離した基点で各正常版の成功と故障版の失敗を確認した。旧全件と候補の各層の実登録で下記の同じ呼び出しが選ばれることを照合。検出は各故障を示す試験単位で確認した。故障版ごとに全スイートを完走させた計測ではない。

|旧不具合|旧 Full と候補 PR / Full に共通の検出試験|観測|
|---|---|---|
|誤受理|p1088_provenance_test.unit|別グラフの状態を認めたため失敗|
|誤った値|p1227_c283_source_native.integration|A-different-tail-preH の C が発行され失敗。誤生成 C は実行せず|
|メモリ破壊|ASan の p1123_01-stutter-less_oom.unit|CLI の境界外書込みを検出。最初に挙げた p1117_01-equality_current.unit は対象の呼出しが無効で、故障版でも成功した|
|rollback|p1272_named_oom.integration|入れ子の CHECK から診断なしで OOM が戻る旧前提を正常・故障の両側で再現し、故障時に原因診断が欠落。復元処理だけを旧版に戻した対照では現在この前提が成立せず成功した|

「誤った値」と「rollback」の2件は、`LiveTail` 専用のC17経路の試験だった。経路と一緒に消したので、今の候補には無い（#2476）。

補助対照の p1088_break_add_oom.unit も、状態を変えたまま返すと no_clobber=0 で失敗した。対象4種類で旧側のみの検出は0件。上記の対照と4種類以外の差は別に評価する。

## 旧ループ入力

現行の受理試験は p2437_loop_places.integration 。既に移行済みの37入力を示す。今回 older.py の差替えをやめ、p1133 と p1188 の対象を admitted.json から直接読む。

|元の系統|入力|引継ぎ先の検証|
|---|---|---|
|p1092|sources/01_scalar_control.nl|CHECK / C17 / native|
|p1092|sources/07_unsupported_constant_break.nl|CHECK / C17 / native|
|p1092|sources/08_unsupported_two_changes.nl|CHECK / C17 / native|
|p1092|sources/09_reachable_continue.nl|CHECK / C17 / native|
|p1092|sources/10_two_break_edges.nl|CHECK / C17 / native|
|p1092|sources/15_return_control.nl|CHECK / C17 / native|
|p1098|sources/08-unsupported-literal-break.nl|CHECK / C17 / native|
|p1123|sources/06-equal-bits-continue.nl|CHECK / C17 / native|
|p1123|sources/07-extra-source-continue.nl|CHECK / C17 / native|
|p1133|sources/96-foreign-operand.nl|CHECK / C17 / native|
|p1133|sources/98-unguarded-result.nl|CHECK / C17 / native|
|p1169|sources/94-phase-shadow.nl|CHECK / C17（停止しない）|
|p1169|sources/95-wrong-arm.nl|CHECK / C17 / native|
|p1169|sources/97-second-writer.nl|CHECK / C17 / native|
|p1169|sources/98-sibling-writer.nl|CHECK / C17 / native|
|p1169|sources/99-literal-carry.nl|CHECK / C17（停止しない）|
|p1176|sources/91-phase-shadow.nl|CHECK / C17（停止しない）|
|p1176|sources/92-inner-effect.nl|CHECK / C17 / native|
|p1176|sources/94-other-phase.nl|CHECK / C17 / native|
|p1176|sources/97-break-store.nl|CHECK / C17 / native|
|p1176|sources/98-second-if.nl|CHECK / C17 / native|
|p1184|sources/94-wrong-phase.nl|CHECK / C17 / native|
|p1188|c254/sources/95-shadow-quantity.nl|CHECK / C17 / native|
|p1188|sources/90-foreign-actual-literal.nl|CHECK / C17 / native|
|p1188|sources/93-actual-arithmetic.nl|CHECK / C17 / native|
|p1193|signature-auth/inline.nl|CHECK / C17 / native|
|p1203|sources/90-wrong-result-type.nl|CHECK / C17 / native|
|p1203|sources/92-insufficient-guard.nl|CHECK / C17 / native|
|p1329|N-two-originals.nl|CHECK / C17 / native|
|p1347|N-third-call.nl|CHECK / C17 / native|
|p1351|N-extra-wrapper.nl|CHECK / C17 / native|
|p1351|N-two-inner.nl|CHECK / C17 / native|
|p1355|N-extra-wrapper.nl|CHECK / C17 / native|
|p1355|N-two-inner.nl|CHECK / C17 / native|
|p1359|N-third-call.nl|CHECK / C17 / native|
|p1364|N-second-wrapper.nl|CHECK / C17 / native|
|p965|sources/loop.nl|CHECK / C17 / native|

## 旧照合の移行先

|旧名|維持する内容|見直す部分|
|---|---|---|
|p1133_native.integration|同名。現在の正例・負例と観測|旧装置の自己照合、過去のzip|
|p1188_native.integration|同名。現在の正例・負例と観測|旧装置の自己照合|
|c17_target_model.integration|同名。target guard・公開観測・ビルド・実行・負例|生成Cの非guard部分の全文固定|
|p2437_loop_places.integration|同名。既受理入力と仕様上の拒否を維持|未対応の扱いを正規名とリネーム版で個別に記録|

基点の Git から照合対象と関連ファイル計82点の復元を確認した。旧 manifest、oracle、zip、過去の証拠はそのまま保全する。p584 は生成 C の guard を除いた全文が等しいという条件を外し、guard の存在、対象モデルの拒否、公開観測、strict C17 と実行を維持する。外部 SDK、cache 照合、独立 R の原本・期待値は変更しない。

p2437 は [P の確認](https://github.com/wakairo/NewLang_Compiler/pull/2454#issuecomment-7987442035) を反映し、原形と改名版を次のように区別する。

|区分|試験と仕様上の期待|現在の観測|
|---|---|---|
|保留（4件）|carried-array と carried-live-pointer。前者は配列を引き継ぎ、後者は生きている外側の z を指す q の読出しが毎回 1 になる|P14-LOOP-CARRY|
|Deferred（2件）|nested。§27.5 で公開実装の下限の外。内側の loop が正常終了し外側が継続する|P14-LOOP-NESTED|
|拒否理由の検査に未到達（2件）|carried-pointer。§3.2 では dangling なポインタが残ること自体を禁止しない。次の反復で loan_read_ptr(q) が終了した寿命を読むのが違反|正例と同じ P14-LOOP-CARRY で先に止まる。寿命検査の成功として数えない|

どの区分も CHECK、通常の C 出力、既存・不在の出力先の全てで既知の位置・診断と終了状態が一致し、標準出力が空で出力先を保全したときだけ上の観測として記録する。予期しない成功、追加の診断、異常終了は失敗する。正例の実装時には PENDING または DEFERRED の該当行を削除し、両形の native O0/O2 まで通す。ポインタの引継ぎ対応時には負例の未到達扱いも外し、不正な読出しそのものの拒否を検証する。

## 運用と復旧

必須名は GCC、GCC Release、Clang、ASan Heavy、ASan Light A、ASan Light B、UBSan、Production CHECK + C17/native reference (NO LLVM; PARTIAL)。ruleset は変更しない。ASan の3つの名前は同一の4分割、UBSan と Production はそれぞれ2分割の全子 job に依存する。どの集約も always() で動く。子の非成功、結果欠落、異なる割当ては失敗。CTest 登録から依存・fixture・lock をまとめ、直列実行を維持する。分割用の .github/ctest-shards/seconds.tsv は #2452 の個別秒から求めた分割の重み。空欄には未計測時の既定値を使う。対象一覧は常に現在の登録から作る。

PR の結果は継承せず、main は毎回全件を実行する。#2449 の継承判定は終了し、時間と実行環境の記録は続ける。main の Full が落ちたら直すか戻すまで次のマージを止め、サイクル完了に main の Full 成功を要する。選択漏れや重大な見逃しは scope.py の choose を常時 Full に戻して全 PR を更新・再実行し、C に報告する。分割自体を戻すときは実行範囲を全件に固定してから戻し、旧必須名の実行を確認する。

## 計測

同じ HEAD で必須8件の完了と試行6件の完了を区別して記録する。試行は workflow の作成から最終ジョブ完了まで、待ち時間、SDK 準備、ビルドを含めて15分以内が採用条件。個別試験の秒数の和は並列実行時の経過時間とは異なる。分割前の [#2452](https://github.com/wakairo/NewLang_Compiler/actions/runs/51278794793) と[初期3回の全件実測](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7989207095) は比較用に残す。
