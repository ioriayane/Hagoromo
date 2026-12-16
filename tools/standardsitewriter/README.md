# StandardSiteWriter

Standard.site対応の動作確認に使う、テスト用ブログのコマンドラインツールです。
記事本体を `tech.relog.test.blog.entry` に、公開用の簡易版を `site.standard.document` に書き込みます。

設計の詳細は [docs/spec_change/standard_site_test_tool.md](../../docs/spec_change/standard_site_test_tool.md) を参照してください。

## 注意

- `site.standard.*` のレコードは本物として書き込まれ、AppViewなどにも配信されます。テスト専用のアカウントを使ってください。
- Hagoromo本体でログインしているアカウントとは別のセッションを使います。ツールでログインしても、Hagoromo本体のセッションは変わりません。

## ビルド

`tests` と同じく、Debugビルドのときだけビルドされます。

```bash
./scripts/build.sh linux path/to/Qt/6.11.0/gcc_64/
```

CMakeで直接ビルドするときは、`StandardSiteWriter` ターゲットを指定します。

```bash
cmake --build build-hagoromo --target StandardSiteWriter
```

実行ファイルは `build-hagoromo/tools/standardsitewriter/StandardSiteWriter` に作られます。
`lib/crypto/encryption_seed.h` が必要です（[開発ガイド](../../CLAUDE.md) の初期セットアップを参照）。

## 使い方

### 1. ログインする

テスト用ブログのアカウントのアプリパスワードでログインします。パスワードは画面に表示されない状態で入力します。

```bash
StandardSiteWriter --account blog login --handle test-blog.example.com
```

- 接続先の初期値は `https://bsky.social` です。変えるときは `--service` で指定します。
- `--account` はセッションの名前です。省略すると `default` が使われます。名前には英数字と `-` `_` を64文字まで使えます。
- アクセストークンの期限が切れると、トークンは自動で更新されます。更新できなかったときは、もう一度 `login` を実行してください。

### 2. publicationを作成する

```bash
StandardSiteWriter --account blog blog create --name "Test Blog" --url https://ioriayane.relog.tech/test_blog
```

`--description` で説明を、`--icon` でアイコン画像を指定できます。1MBを超える画像は、アップロードの前に1MB以下に圧縮されます。
作成したpublicationは `blog list` で確認できます。

### 3. 記事を作成する

```bash
# 公開する
StandardSiteWriter --account blog entry create --title "Test" --text article.md --tags a,b

# 下書きとして作成し、あとで公開する
StandardSiteWriter --account blog entry create --title "Draft" --draft
StandardSiteWriter --account blog entry publish <rkey>

# 予約投稿（1時間後の公開日時）
StandardSiteWriter --account blog entry create --title "Scheduled" --published-at +1h

# 30件をまとめて作成する
StandardSiteWriter --account blog entry create --title "Bulk" --count 30
```

- 本文は `--text`（Markdownファイル）か `--body` で指定します。省略すると定型文が使われます。
- publicationが2つ以上あるときは、`--blog` にrkeyかat-uriを指定します。
- 記事の一覧は `list` で、rkeyと状態（`draft` / `published` / `scheduled` など）を確認できます。

### 4. 検証用のファイルを書き出す

```bash
StandardSiteWriter --account blog export --out out
```

`out` をWebサーバーのドキュメントルートとみなして、次のファイルが書き出されます。

- `out/.well-known/site.standard.publication/test_blog`（publicationの検証用）
- `out/test_blog/entries/<rkey>/index.html`（公開済みの記事のページ）

書き出したファイルは、手作業でWebサーバーにアップロードしてください。

### 5. 読む側のアカウントで購読する

Hagoromoで使うアカウントで別のセッションを作り、publicationを購読します。

```bash
StandardSiteWriter --account reader login --handle reader.example.com
StandardSiteWriter --account reader subscribe at://did:plc:.../site.standard.publication/<rkey>
```

購読を解除するときは `unsubscribe` を使います。

### 6. 後片付け

```bash
StandardSiteWriter --account blog clean
StandardSiteWriter --account blog logout
```

- `clean` を実行すると、テスト用ブログの記事（`entry` と、対応する `site.standard.document`）がすべて削除されます。publicationと購読は削除されません。
- 他のサービスで作成したものも含めて `site.standard.document` をすべて削除するときは、`--all-documents` を付けます。
- `logout` を実行すると、保存したセッションのファイルが削除されます。

## コマンド一覧

| コマンド | 内容 |
|---|---|
| `login --handle <handle> [--service <url>]` | アプリパスワードでログインし、セッションを保存する |
| `logout` | 保存したセッションを削除する |
| `blog create --name <name> --url <https url>` | publicationを作成する |
| `blog list` | 自分のpublicationの一覧を表示する |
| `blog delete <rkey>` | publicationを削除する |
| `entry create --title <title>` | 記事を作成する |
| `entry publish <rkey>` | 下書きを公開する |
| `entry update <rkey>` | 指定した項目を置き換え、`updatedAt` を更新する |
| `entry delete <rkey>` | 記事を削除する |
| `list` | 記事の一覧を表示する |
| `subscribe <at-uri>` / `unsubscribe <at-uri>` | publicationを購読する、購読を解除する |
| `clean [--all-documents]` | 記事をすべて削除する |
| `export --out <dir> [--blog <rkey\|at-uri>]` | 検証用のファイルと記事ページを書き出す |

`entry create` / `update` で使えるオプション：

| オプション | 内容 |
|---|---|
| `--title <title>` | タイトル |
| `--text <file>` / `--body <text>` | 本文（ファイルか文字列） |
| `--path <path>` | 記事ページのパス（初期値は `/entries/<rkey>`） |
| `--draft` | 下書きとして作成する（`create` のみ） |
| `--published-at <time>` | 公開日時。`now`、`+1h` や `-2d` のような現在からの差（単位は `s` `m` `h` `d`）、ISO 8601で指定する |
| `--updated-at <time>` | 更新日時（書き方は `--published-at` と同じ） |
| `--tags <a,b>` | タグ（カンマ区切り） |
| `--cover <file>` | カバー画像（1MBを超える画像は圧縮される） |
| `--count <n>` | 作成する件数（`create` のみ） |
| `--blog <rkey\|at-uri>` | 記事を書くpublication（`create` のみ） |

その他：

- `--verbose` を付けると、通信の詳細なログが出力されます。
- `--help` でオプションの一覧が表示されます。

## 異常系のテストデータ

Hagoromoで不正なデータの扱いを確認するために、`entry create` で次の記事を作成できます。

| 作成する記事 | 指定するオプション |
|---|---|
| `entry` のない `site.standard.document` だけの記事 | `--document-only` |
| 他人のpublicationを名乗る記事 | `--site at://<他のアカウントのDID>/site.standard.publication/<rkey>` |
| `site` がhttpsの単独の記事 | `--document-only --site https://example.com` |
| `textContent` のない記事 | `--no-text-content` |

## セッションの保存先

セッションはアカウントごとに次のファイルに保存されます。

- Linux: `~/.config/relog/StandardSiteWriter/session_<account>.json`
- macOS: `~/Library/Preferences/relog/StandardSiteWriter/session_<account>.json`
- Windows: `%LOCALAPPDATA%\relog\StandardSiteWriter\session_<account>.json`

トークンは暗号化して保存され、ファイルは所有者だけが読み書きできます。アプリパスワードは保存されません。
