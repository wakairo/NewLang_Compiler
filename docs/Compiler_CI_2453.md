# Compiler CI の選択と検証（Track T、#2453）

[条件付きGO](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7985608127) による試行。基点は #2452 が入った edda6c4c。2026-12-23 の[オーナー確認済みの裁定](https://github.com/wakairo/NewLang_Compiler/pull/2454#issuecomment-7989467750) により、以下の26件に限って PR と main で実行範囲を分ける。

## どの変更で何を走らせるか

|必須の範囲|対象と条件|
|---|---|
|PR|通常の PR。src/semantic_check.c など src/ の変更も含む。指定の rollback 26件から代表8件を実行し、その他の登録は新規分も含めてすべて実行する。|
|全件（Full）|main、必須 workflow の手動実行、下記の条件に該当する PR。26件すべてと、その他の全登録を実行する。|

[選択規則](../.github/ctest-shards/scope.py) は、次のどれか一つでも該当すれば PR でも全件を実行する。

- [対応表](../.github/ctest-shards/rollback.tsv) の26入力、p1673_probe のソース（tests/p1673/ の C・ヘッダー）、tests/p1738/CMakeLists.txt、.github/ の変更。
- PR のイベントに ci-full ラベルがある。必要なら PR 更新前に付ける。ラベルを付けるだけでは再実行しない。
- 差分が空、取得・解釈不能、またはチェックアウトした merge の親がイベントの base・head と一致しない。第一親からの差分はリネームの両端を含める。

[訂正](https://github.com/wakairo/NewLang_Compiler/pull/2454#issuecomment-7989703979)に従い、root や他の CMakeLists.txt、cmake/ の変更だけでは全件にしない。通常 PR でも26件の登録名と実コマンドを照合し、一致しなければ失敗する。

手動再検証には同じ ref で compiler-ci と compiler-frontend-ci を両方起動する。補助の検証はこの2範囲に影響しない。既存の早期 ASan・UBSan は着手判断にのみ使う。毎週日曜 04:23 UTC とリリース前の手動検査では p2429 の forms と random に対し各要求を単独で失敗させる場合と以後も失敗させる場合を全番号で照合する。

## 検査単位と追加時の判断

|検査単位|主な失敗の観測と維持する軸|構成|
|---|---|---|
|CHECK、所有権・借用・合流、発行元|正例と境界、別グラフの同形状態、終了した寿命、偽の権限の拒否。複数の状態が干渉する組は個別に残す|全構成の登録どおり|
|C17、native、範囲証明・更新・ループ|値、出力、exit、診断。更新後の事実、合流と次の反復を組み合わせる|GCC Debug/Release、Clang、両 sanitizer、LLVM なしの Production|
|OOM、rollback、teardown|確保失敗、既存状態、不在出力、同じ context の再試行。代表化の単位は以下の同一モードの経路包含のみ|全構成。p1738 の通常 native 試験は常に残す|
|ビルド固有の検査|format、最適化時の差、メモリと未定義動作、LLVM の C API、LLVM なしの起動|Clang、GCC Release、ASan、UBSan、LLVM あり、Frontend の各専用検査|

新規登録は PR と全件の両方に入る。PR に仕様箇所、正常・境界・拒否のどれを検査するか、固有の検出対象、必要な構成を書く。独立な値は同値クラスの代表を使い、相互作用はペアまたは必要な多因子を明記する。上の表は分類であり、全テスト間で独立性を証明したわけではない。未分類の検査を推測で除外しない。回帰は最小化して PR に入れる。

## OOM の対応表と追試

[rollback.tsv](../.github/ctest-shards/rollback.tsv) の各行の test は Full で維持する旧名、representative は PR の引継ぎ先。同名なら残留。check は CHECK の失敗回数、each_output は既存・不在の出力先それぞれの失敗回数、paths は重複を除いた経路数。代表も全確保番号を検査する。既存 C の保存、不在のままの確認、再試行と seal の検査を省かない。

Linux、GCC 14 Debug、同一の非 PIE probe で比較した。確保を実際に失敗させたときのラッパーから main までの全呼出し位置、CHECK / 既存 / 不在、probe モードを区別した。起動側 libc の可変アドレスと失敗番号をキーから外す。全26入力で184,301回、代表8入力の再実行で55,113回。ともに固有6,475経路で、各旧入力から引継ぎ先への差集合はすべて空。例えば p1806 は p1810 にない5経路があり残した。これは同じビルド上の経路包含で、入力値や将来の実装での等価性は保証しない。実装や入力の変更で包含が崩れたら行を自身に戻す。再計測せずに新たな除外を追加しない。

```sh
CC=gcc-14 cmake -S . -B build-audit -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug -DNEWLANG_FRONTEND_ONLY=ON
cmake --build build-audit --target p1673_probe --parallel 3
python3 .github/ctest-shards/audit_oom.py build-audit /tmp/newlang-oom-audit
```

出力先には未作成のディレクトリを使う。計測は作業用コピーにだけ加える。before と after の生ログと同一バイナリを一緒に扱い、別ビルドのアドレスを比較しない。

### p2429 の ASan 専用分割

[初版の ASan a2](https://github.com/wakairo/NewLang_Compiler/actions/runs/51294954972/job/158455253511) で p2429_allocations_rollback.unit が90秒でタイムアウトし、ローカルの ASan 単独実行でも再現した。ASan だけ旧1件を p2429_allocations_rollback_0.unit から _3.unit の4件に置き換えた。各90秒のまま、既存の p2119_owned の分割機能で番号を4で割った余りごとに検査する。ASan は Full 1,697件、PR 1,679件。他の構成は旧1件を維持する。seconds.tsv の4件の重みは #2452 の ASan 36.58秒の4分の1ずつである。

同一 GCC 14 Debug 非 PIE の作業用 probe で、malloc / calloc / realloc の失敗時に登録・CHECK の別、番号、ラッパーから main までの呼出し位置を記録し、旧1回と4回の和を重複込みで比較した。登録3,613点（904 + 903 × 3）、CHECK 1,452点（363 × 4）。5,065点すべてが1回ずつ同一経路を通り、番号を除く固有経路も双方1,080件。再試行、snapshot、診断条件、入力は同一で、番号の間引きはない。各分割の件数は CTest の詳細ログで確認できる。

## 検出力の確認

[対象の事前登録](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7985760959) と [対照の訂正](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7986154626)。隔離した基点で各正常版の成功と故障版の失敗を確認した。旧全件と候補の各層の実登録で下記の同じ呼び出しが選ばれることを照合。検出は各故障を示す試験単位で確認した。故障版ごとに全スイートを完走させた計測ではない。

|旧不具合|旧 Full と候補 PR / Full に共通の検出試験|観測|
|---|---|---|
|誤受理|p1088_provenance_test.unit|別グラフの状態を認めたため失敗|
|誤った値|p1227_c283_source_native.integration|A-different-tail-preH の C が発行され失敗。誤生成 C は実行せず|
|メモリ破壊|ASan の p1123_01-stutter-less_oom.unit|CLI の境界外書込みを検出。最初に挙げた p1117_01-equality_current.unit は対象の呼出しが無効で、故障版でも成功した|
|rollback|p1272_named_oom.integration|入れ子の CHECK から診断なしで OOM が戻る旧前提を正常・故障の両側で再現し、故障時に原因診断が欠落。復元処理だけを旧版に戻した対照では現在この前提が成立せず成功した|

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

必須名は GCC、GCC Release、Clang、ASan Heavy、ASan Light A、ASan Light B、UBSan、Production CHECK + C17/native reference (NO LLVM; PARTIAL)。ruleset は変更しない。ASan の3つの名前は同一の4分割、UBSan と Production はそれぞれ2分割の全子 job に依存する。どの集約も always() で動く。子の非成功、結果欠落、異なる割当ては失敗。CTest 登録から依存・fixture・lock をまとめ、直列実行を維持する。seconds.tsv は #2452 の個別秒から求めた分割の重み。空欄には未計測時の既定値を使う。対象一覧は常に現在の登録から作る。

PR の結果は継承せず、main は毎回全件を実行する。#2449 の継承判定は終了し、時間と実行環境の記録は続ける。main の Full が落ちたら直すか戻すまで次のマージを止め、サイクル完了に main の Full 成功を要する。選択漏れや重大な見逃しは scope.py の choose を常時 Full に戻して全 PR を更新・再実行し、C に報告する。分割自体を戻すときは実行範囲を全件に固定してから戻し、旧必須名の実行を確認する。

## 計測と分割数の判断

固定 HEAD ごとに必須完了までの経過時間、子と集約を含む runner 分、個別 CTest 秒の合計、再試行と機種を併記する。分割前の #2452 は [LLVM あり](https://github.com/wakairo/NewLang_Compiler/actions/runs/51278794793) と [Frontend](https://github.com/wakairo/NewLang_Compiler/actions/runs/51278794706) の8件で合計236.85 runner 分。[初期3回の全件実測](https://github.com/wakairo/NewLang_Compiler/issues/2453#issuecomment-7989207095) では、最後まで残ったのは Production だった。

Production を1から2分割に、UBSan を3から2分割にし、ビルドする job は11件に保つ。Production は両方で LLVM なしの構成、登録確認、実 CLI 起動を検証する。集約完了までの時間には実行機の違いや同時に動く PR の影響がある。

|過去3回のログを新配分で集計した試験部分の目安|全件|通常 PR|
|---|---:|---:|
|Production（2分割）|17.2〜19.3分|15.2〜17.1分|
|UBSan（2分割）|24.9〜25.4分|20.5〜21.9分|

各試験の個別秒に占有する並列枠数を掛けて足し、Production は4、UBSan は3で割った。直列試験は全枠を占める。各回の長い側を示す。ビルド、待ち行列、空き枠の時間を含まない試算であり、所要時間は実測で判定する。#2454 自体は .github/ を変更するので全件。代表8件を使うときの時間は、採用後に初めて src/ を変更し全件の例外に当たらない PR で測る。
