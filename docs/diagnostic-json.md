# 診断のJSON形式（試作、#2584）

`--diagnostic-format=json` を付けると、標準エラー出力の全部が、1行に1つのJSONになります。合否、終了コード、標準出力は変わりません。人向けの文と同じデータから作ります。

- **`null` は「コンパイラが、その情報を渡せない」という意味です。** 推測で埋めた値はありません。
- `format` は `0` です。形はまだ約束しません。固める時に `1` にします。
- 知らない `record` と、知らない欄は、読み飛ばしてください。

## 行の種類

| `record` | いつ | 欄 |
| --- | --- | --- |
| `start` | 最初に1行 | `format`、`compiler` |
| `refusal` | 断った所ごと | 下の表 |
| `advice` | `refusal` のすぐ後 | 下の表 |
| `checked` | `--errors=some` で、足りない条件を写しに足して検査した後 | `refusal`（番号）、`enough`（その条件で通るか）、`instead`（通った別の直し） |
| `left` | 関数の残りを調べない時 | `refusal`、`function` |
| `note` | 受理した時の知らせ | `code`、`message`、`place` |
| `error` | 場所の無い失敗（ファイルが無い、指定の誤りなど） | `code`、`message`、`detail` |
| `end` | 最後に1行 | `status`（終了コード）、`search` |

最後に `end` が無い出力は、途中で切れています。

`search` は、追加の検査がどう終わったかです。`off`（していない）、`complete`（写しが通る所まで調べた）、`stuck`（先へ進めない）、`checks`（回数の上限）、`time`（9秒の上限）、`failure`（コンパイラの失敗）のどれかです。`left` があれば、`complete` でもその関数の残りは調べていません。

## `refusal`

| 欄 | 意味 |
| --- | --- |
| `number` | この出力の中の番号 |
| `code` | 診断の識別子（`USIZE-DIVISION-NONZERO` など） |
| `cause` | `unproved`（条件を証明できない）、`limit`（探索や大きさの上限）、`unsupported`、`wrong`（型や所有の誤り）、`syntax`、`host`、`internal` |
| `message`、`file` | 人向けの文と同じ |
| `place` | `start` と `end`（`end` は含まない）、`text`（そこに書いてある文字）。`column` と `byte` はバイトで数え、`byte` は0から始まる |
| `calls` | この誤りに至る呼出しの場所 |
| `verdict` | `true` なら、作者のソースをそのまま検査した結果。`false` なら、直した写しを検査した結果 |
| `assumes` | 同じ関数の、先に仮に直した `refusal` の番号。`0` は、知らせていない所 |
| `changed_elsewhere` | ほかの関数で、先に仮に直した `refusal` の番号 |

`unsupported` は、「言語に無い」と「このコンパイラにまだ無い」を区別しません。検査器が区別を持っていないためです。

## `advice`

| 欄 | 意味 |
| --- | --- |
| `operation` | 条件を求めている式 |
| `needed` | 足りない条件（文） |
| `known`、`known_from` | 証明済みの事実と、その由来。**今はいつも `null`** |
| `fixes` | 直し方。0個のこともある |

`fixes` の中身：

| 欄 | 意味 |
| --- | --- |
| `kind` | `spelling`、`branch`、`promise`、`type`、`assert` |
| `certainty` | `certain`、`likely`、`author`（作者が決める） |
| `changes_meaning` | プログラムの意味を変えるか。`null` は分からない |
| `text` | 人向けの文 |
| `edits` | 置き換える場所 `replace` と、置き換える文 `with`。機械で当てられない直しは `null` |

**道具が人に聞かずに当ててよいのは、`certainty` が `certain` で、`changes_meaning` が `false` の物だけです。** `assert` を足す直しは、条件が偽の時にプログラムを止めるので、いつも `author` です。当てた後は、もう一度検査してください。
