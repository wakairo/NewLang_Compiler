# Trial 11 独立 R freeze

[Issue #2192](https://github.com/wakairo/NewLang_Compiler/issues/2192) が指定する T01–T15 の R 固定 suite。基点は protected main `0aad269f9d3d2b11970d66c3c366be6634da7f30`。Trial 11 の source oracle は Issue が指定した [Draft17.48 §18.1d](https://github.com/wakairo/NewLang_Compiler/blob/46ca04d8b98e47d99f0f817aed5507312045ef0b/docs/reference/NewLang_v0_spec_Draft17_48.md#181d-draft1748--bounded-ordinary-non-copy-whole-value-transport-in-the-selected-two-h-unit) と引用節、および [C FREEZE v1 の合格範囲](https://github.com/wakairo/NewLang_Compiler/issues/2136#issuecomment-7614574219)。基点の [Compass](https://github.com/wakairo/NewLang_Compiler/blob/0aad269f9d3d2b11970d66c3c366be6634da7f30/docs/NewLang_Project_Compass.md) から CURRENT_SPEC を確認した。基点で選択済みの Draft は 17.47、Issue 指定の source ref で選択される Draft は 17.48。

## 固定する分母

`manifest.json` の必須 source は正例 28、負例 18。正例には 3 allocation world を適用する。既存 return と P733 local→Return は指定基点の公開 fixture、custody・retained・fork は同じ基点の公開 fixture を出発点にした。各 source は独立した物理入力として保存し、manifest に SHA-256、対応行、値と観測条件を記録した。`owned_oracle.json` には source-issued fragment の照合条件と、別の 12 件の候補改変を固定した。

| 行 | 固定した witness と主な oracle |
| --- | --- |
| T01–T04 | Custody の第1 None、第2 None、両 Some の accept と明示的な pre-consume refusal。解放の順は 0件、head、tail→head。accept は recipient が元の packet を格納し return 後に caller が抽出。refusal は recipient 未実行、元の packet の caller terminal と空 sink の抽出を観測。 |
| T05 | Retained の None と Some(head)。Copy MATCH の両 arm で packet が Available、join 後に同じ tail を一度 terminal へ渡す。 |
| T06–T07 | 既存 producer の直接 Return と local→Return。後者は既存の別名、field 順、payload 29/211 を維持。通常 stdout と named C17 の raw bytes を照合する。 |
| T08 | Lexical move の1/2 hop を accept、refuse、retained、fork のそれぞれで実行。各 donor が Consumed、各 destination が fresh、元の tail heap root と package は保存。 |
| T09a | 完全 constructor と local について、tail と明示 Return の4形。各 producer は同じ4 formal、1回の head-link Change/Reset、free 0。 |
| T09b | LiveTail relay の直接 formal／local と tail／Return の4形、1/2 call。source/formal/result の関係と free 0 を照合。 |
| T10–T11 | OneBacking の Some binder から全体分解、slot、H、元の解放。OneBacking relay は head/tail のどちらか一方の site に1/2 call。head site は第2 None でも元の backing を完全に解放。 |
| T12 | Fork の None と Some(head) の両 normal arm が同じ packet を consume。tail 解放後に join、head は join 後に解放。 |
| T13 | 誤った ptr/O/R/A/D/backing、stale root、競合 loan、foreign world、部分発行と head-link precondition を source rejection または独立 candidate mutation で照合。 |
| T14 | Consumed 済み donor/formal/local/packet/field、二重 terminal、部分 pattern、discard、exit cleanup 欠落、consume/retain join 不一致。 |
| T15 | 不適用 recipient、sink current-state の候補改変、compiler allocator の実 ENOMEM。CHECK または C17 出力前の拒否と既存の named C の保全を確認。 |

16 個の `pairs-*` source が transport（zero-hop control／lexical／LiveTail relay／OneBacking relay）、文脈、producer の4形、名前の摂動、順序の摂動を pairwise で覆う。各 source で実 allocator の3 world を回すため、failure world と各軸の組も覆う。第1 None では transport に到達せず、第2 None では head の OneBacking relay だけが到達し得る。追加 transport は1 unit につき1種。必須行の個別 witness で hop、site、policy、旧経路を補った。

行列外の追加観測は `extra-fork-copy-alias`。Draft17.48 §18.1d が明示する、fork の Some(head) arm で terminal の Copy ptr 引数だけを一度別名化する形。元の A/D と fork の同一 packet／同一 release 条件を維持する。C への報告対象として記録し、必須分母から除いた。

一般 non-Copy product、追加操作を持つ relay、別 package の IF/Return join、refund、H+T、#2116 は対象外。U3–U6 は再利用の予測に留める。

## 実行と判定

固定内容の確認は Python 3.10 以上で行う。

```sh
python3 tests/track_r/trial11/run.py --verify
```

C が exact public HEAD を開示した段階で、その checkout の通常の `newlangc`、GCC、Clang、Linux/glibc と GNU 互換 linker を使う。別 checkout のビルドに対し、freeze 側から起動する。例の変数は実際の検証対象に設定する。

```sh
python3 tests/track_r/trial11/run.py \
  --head "$TRIAL11_HEAD" --checkout "$TRIAL11_CHECKOUT" \
  --compiler "$TRIAL11_COMPILER" --evidence "$TRIAL11_NEW_EVIDENCE" \
  --owned-probe "$TRIAL11_OWNED_PROBE"
```

GCC と Clang の strict C17、O0/O2 で通常 C をまずビルドし、native exit 0 と空の stdout/stderr を確認する。観測ビルドでは、既存 C17 observer macro と linker wrap を使う。wrap は指定した allocator 呼び出し自体に NULL を返し、残りは libc へ委譲する。observer は C の payload、link、custody、cleanup 値を読む。タグ、値、所有権、free を修正しない。ポインタは実 allocation site の相関に限って用いる。C の hook／型表現が変わった場合、同じ `R11` event を出す読み取り専用ヘッダーを `--observer` で与え、そのハッシュと結果を保存する。比較対象はソースと固定 trace oracle。C 自体の表現と emitter が維持する物理 copy の数には条件を設けない。

compiler allocator は `malloc/calloc/realloc` の実呼び出しに、1 invocation あたり1回 ENOMEM を注入する。probe ありの対照で実呼び出し回数を計測し、通常は各 ordinal に対して CHECK/stdout/named を個別プロセスで記録する。対象 ordinal まで到達したことをログで確認する。拒否時の無出力・named sink 保全と、正常に回復した完全同一出力は別の観測として残す。注入点が必須の証明生成・発行に当たるかは、元の診断と証拠から判定する。`--oom sample` は計測点の先頭・中央・末尾の試走用。

通常 CLI の CHECK で実 source から checked-owned state を構築する。証明内の fresh placement、world、availability、relay entry/exit と candidate 改変は以下の追加 probe で照合する。公開 CLI は candidate 入力口を提供していないため、exact HEAD が開示された後、公開された owned API に合わせる。probe は production の checker から実 fragment を取得し、失敗時も元の証拠ファイルを保全する。source 範囲、実 world、基になった original をトレースで示す。実 source と独立候補の区別や candidate validator の呼び出しを確認してから判定する。

```text
PROBE inspect HEAD SOURCE MANIFEST CASE_ID OWNED_ORACLE
PROBE mutate HEAD SOURCE OWNED_ORACLE MUTATION_ID EXISTING_C ABSENT_C
```

`inspect` は実 source 由来の観測を stdout に記録する。`mutate` は未変更の対照が同じ validator を通ることを先に確かめ、一か所を改変した candidate を actual emitter gate に渡す。gate の拒否は exit 3、診断と実際の改変情報は stderr。既存 C は sentinel のまま、新規 C は未作成、stdout は空。occupied／Unknown の場合は pre-consume の packet availability と無効果も記録する。

runner は実行の stdout/stderr/exit、成果物、使用したバイナリのハッシュを新規 evidence directory に保存する。CHECK− では拒否位置を実際の診断で照合し、無関係な parser 拒否や oracle 誤りを区別する。検査なし、未到達、観測欠落、機材不備、手動照合待ち、実際の不一致を `results.json` で識別する。unsafe な誤受理または偽造 candidate の出力は STOP として残りを止め、C に報告する。ACTUAL/FINAL は元の結果を保存した上で Issue #2192 に投稿し、個別 GET で確認する。
