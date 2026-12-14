# Standard.siteのテスト用記事作成ツール

## 背景と目的

- Standard.site対応の動作確認には、実際に記事のあるブログが必要である。
- 実働しているブログでテストデータを作ると、無意味な記事が購読している他のユーザーにも表示されてしまう。
- そのため、Web画面のない簡易的なテスト用ブログシステムを、`tools/` 配下のコマンドラインツールとして作る。

## 基本方針

- 通常のブログシステムと同じ構成にする。
  - ブログ独自の記事レコード（フルスペック）を `tech.relog.test.blog.entry` に保存する。
  - 同時に、その簡易版を `site.standard.document` として作成する。
  - ブログ独自のレコードにすることで、Standard.siteの表現力の制約を受けない。
  - Hagoromoの長文投稿（`site.mochott.article` と `site.standard.document` を同じrkeyで作成）と同じ構成である。
- `site.standard.*` のレコードは本物を操作する。
  - AppViewなどに流れても問題ない。
  - テスト専用のpublicationを作るため、購読しない限り他のユーザーのカラムには表示されない。
- Hagoromoの修正は不要とする。
  - Hagoromoが読むのは `site.standard.*` だけのため、現在の実装のまま一覧、全文表示、カラム、リアルタイム受信を確認できる。
  - `tech.relog.test.blog.entry` はHagoromoからは参照しない。

## レコードの構成

| レコード | 役割 | rkey |
|---|---|---|
| `tech.relog.test.blog.entry` | テスト用ブログの記事本体 | TID（新規作成時に採番） |
| `site.standard.document` | 記事の公開用の簡易版 | `entry` と同じ |
| `site.standard.publication` | テスト用ブログのpublication | TID |
| `site.standard.graph.subscription` | 読む側のアカウントでの購読 | TID |

### `tech.relog.test.blog.entry`

- Lexiconの定義（JSON）はツールのフォルダ（`tools/standardsitewriter/lexicons/`）に置く。
  - Hagoromoのビルドやレキシコンの自動生成（`scripts/defs2struct.py`）の対象にはしない。
  - PDSが知らないLexiconのため、書き込み時は検証しない（`validate=false`）。
- 主なフィールド
  - `publication`（必須。記事が属する `site.standard.publication` のat-uri）
  - `title`（必須）
  - `path`（必須。記事ページのパス。例: `/entries/<rkey>`）
  - `content`（必須。本文）と `contentFormat`（`markdown` など）
  - `status`（`draft` / `published`）
  - `tags`
  - `coverImage`（blob）
  - `createdAt` / `updatedAt` / `publishedAt`

### `site.standard.document` への変換

| `site.standard.document` | 内容 |
|---|---|
| `site` | テスト用ブログのpublicationのat-uri |
| `path` | `entry.path` |
| `title` | `entry.title` |
| `description` | 本文の先頭の一部 |
| `textContent` | 本文の平文 |
| `publishedAt` / `updatedAt` | `entry` と同じ |
| `tags` / `coverImage` | `entry` と同じ（blobは同じものを参照する） |

- `content`（サービス独自のopen union）は使わない。

## 記事の状態と書き込み

- `entry` と `site.standard.document` は `com.atproto.repo.applyWrites` で1回の書き込みにまとめる。
  - 片方だけが書かれた状態が残らないようにする。
- 下書き
  - `entry` だけを作成し、`site.standard.document` は作成しない。
  - Standard.siteには下書きを表す仕組みがないため、ブログ側の状態として表現する。
- 公開
  - `entry` の `status` を `published` にし、`site.standard.document` を作成する。
- 予約投稿
  - `site.standard.document` の `publishedAt` を未来の日時にして作成する。
- 更新
  - `entry` と `site.standard.document` を同時に更新する。
- 削除
  - `entry` と `site.standard.document` を同時に削除する。

## コマンド

ツール（実行ファイル）は `StandardSiteWriter`（`tools/standardsitewriter/`）とする。既存のツールと同じくC++（Qt）で作成し、HagoromoLibを利用する。
ツールはDebugビルドのときだけビルドされる（`tests` と `tools` はDebugビルドのときだけ追加される）。

```
StandardSiteWriter --account blog login --handle test-blog.example.com [--service https://bsky.social]
StandardSiteWriter --account blog logout
StandardSiteWriter --account blog blog create --name "Test Blog" --url https://ioriayane.relog.tech/test_blog
        [--description ...] [--icon img.png]
StandardSiteWriter --account blog blog list|delete <rkey>
StandardSiteWriter --account blog entry create --title ... [--text file.md | --body ...] [--path /entries/a]
        [--draft] [--published-at now|+1h|-2d|ISO] [--updated-at ...] [--tags a,b] [--cover img.png]
        [--count 30] [--blog <rkey|at-uri>] [--site <at-uri|https>] [--no-text-content] [--document-only]
StandardSiteWriter --account blog entry publish|update|delete <rkey>
StandardSiteWriter --account blog list
StandardSiteWriter --account blog clean [--all-documents]
StandardSiteWriter --account blog export --out dir [--blog <rkey|at-uri>]
StandardSiteWriter --account reader subscribe|unsubscribe <publication at-uri>
```

- `--account` で使用するアカウント（保存したセッションの名前）を指定する。省略時は `default` とする。
  - ファイル名に使うため、英数字と `-` `_` だけ（64文字まで）とする。
- 通信の詳細なログ（HagoromoLibのログ）は出力しない。`--verbose` を付けたときだけ出力する。

| コマンド | 内容 |
|---|---|
| `login` | アプリパスワードでログインし、セッションを保存する |
| `logout` | 保存したセッションを削除する |
| `blog create` | `site.standard.publication` を作成する |
| `blog list` / `delete` | 自分の `site.standard.publication` の一覧の表示、削除 |
| `entry create` | 記事を作成する（`--draft` なしなら公開まで行う）。`--count` で一括作成する |
| `entry publish` / `update` / `delete` | 記事の公開、更新、削除 |
| `list` | テスト用ブログの記事の一覧を表示する |
| `subscribe` / `unsubscribe` | 読む側のアカウントでpublicationを購読する、購読を解除する |
| `clean` | テスト用ブログの記事をすべて削除する |
| `export` | `.well-known` と記事ページのHTMLを書き出す |

### `entry create`

- 記事を書くpublicationは `--blog`（rkeyかat-uri）で指定する。省略時はアカウントにpublicationが1つだけならそれを使う。
- 本文は `--text`（ファイル）か `--body` で指定する。省略時は作成日時を入れた定型文にする。
- `path` の省略時は `/entries/<rkey>` とする。`..` を含むパスは使えない。
- `--count` で一括作成するときは、タイトルに `(1/30)` のように番号を付け、`--published-at` の日時から1秒ずつさかのぼらせる（最後の記事が指定した日時になる）。
- 1記事ごとに1回の `applyWrites` で書く。

### `entry publish` / `update` / `delete`

- `publish`: 下書きの `entry` を `published` にし、`site.standard.document` を作成する。`publishedAt` は `--published-at`（省略時は現在）。`site.standard.document` がすでにあればエラーにする。
- `update`: 指定した項目（`--title` / `--text` / `--body` / `--path` / `--tags` / `--cover` / `--published-at`）を置き換え、`updatedAt` を `--updated-at`（省略時は現在）にする。公開済みなら `site.standard.document` も更新する（なければ作成する）。
- `delete`: `entry` と同じrkeyの `site.standard.document` のうち、存在するものを削除する。

### `list`

- `entry` と `site.standard.document` をrkeyで突き合わせ、rkeyの順（作成順）に表示する。
- 状態は `draft` / `published` / `scheduled`（`publishedAt` が未来） / `no-document`（公開済みなのに `site.standard.document` がない） / `document-only`（`entry` のない `site.standard.document`。`site` も表示する）とする。

### `clean`

- 以下を削除する（`applyWrites` は1回100件まで）。
  - すべての `entry`
  - `entry` と同じrkeyの `site.standard.document`
  - `site` が自分のpublicationの `site.standard.document`（`--document-only` で作成した記事など）
- `--all-documents` を付けると、他のサービスで作成したものも含めて `site.standard.document` をすべて削除する。
- publicationと購読は削除しない（`blog delete` / `unsubscribe` で削除する）。

### `export`

- `--out` のフォルダを公開するWebサーバーのドキュメントルートとみなして書き出す。
  - `<out>/.well-known/site.standard.publication/<publicationのパス>`
  - `<out>/<publicationのパス>/<entry.path>/index.html`（公開済みの `entry` のみ）
- `--blog` を省略したときは、urlがhttpsの自分のpublicationをすべて書き出す。

### 異常系のテストデータ

Hagoromoの確認に使うため、`entry create` のオプションで以下を作成できるようにする。

- `entry` なしで `site.standard.document` だけを書く（`--document-only`）。
- 他人のpublicationを名乗る記事を書く（`--site` に他のアカウントのpublicationを指定する）。
- `site` がhttpsの単独の記事を書く（`--document-only --site https://...`。自分のpublicationがなくてもよい）。
- `textContent` のない記事を書く（`--no-text-content`）。

### 認証

- アプリパスワードでログインする（`com.atproto.server.createSession`）。
  - アプリパスワードは入力で受け取り、ログには出力せず、保存もしない。
  - テスト専用のアカウントのアプリパスワードを使う。
- 毎回 `createSession` を呼ぶとレートリミットにかかりやすいため、ログインで得たセッション（`accessJwt` / `refreshJwt`）を保存して使い回す。
  - ログイン後は、`createSession` の応答の `didDoc` にあるPDS（`#atproto_pds`）へ直接接続する（なければログインした接続先）。
  - コマンドの実行時は保存した `accessJwt` を使う。
  - `accessJwt` の期限（JWTの `exp`）が切れている（残り60秒未満）なら、使う前に `com.atproto.server.refreshSession` で更新し、新しいトークンを保存し直す。
  - 期限内でも `ExpiredToken` で失敗したら、更新して1回だけ送り直す。
  - `refreshJwt` も無効になっていたら、再度 `login` を求める（自動ではアプリパスワードを入力させない）。
- セッションはファイルに保存する。
  - 環境変数は、ツールから呼び出し元のシェルの環境変数を書き換えられないため使わない。`refreshSession` は `refreshJwt` も新しいものに置き換える（古いものは使えなくなる）ので、更新後のトークンを保存できないと、次の実行で再ログインが必要になる。
  - 保存先はリポジトリの外のユーザーごとの設定フォルダ（`QStandardPaths::AppConfigLocation`。例: `~/.config/relog/StandardSiteWriter/`）とし、アカウントごとに `session_<account>.json` を作る。
  - 内容は `did` / `handle` / `service`（PDS） / `accessJwt` / `refreshJwt`。
  - `accessJwt` と `refreshJwt` は、Hagoromoがアカウントの `refresh_jwt` を保存するときと同じく `Encryption`（`lib/crypto`）で暗号化して保存する。
  - ファイルの権限は所有者だけが読み書きできるようにする（Unixは `0600`）。
  - `logout` でファイルを削除する。
- Hagoromo本体が保存しているアカウントのセッションは使わない。
  - `refreshJwt` は使うと置き換わるため、Hagoromoとツールの両方で同じセッションを更新すると、もう一方がログアウト状態になる。
- 書く側（テスト用ブログのアカウント）と読む側（Hagoromoで使うアカウント。`subscribe` で使う）は、`--account` でセッションを切り替えて使う。

## 検証用のファイル

### `.well-known`

- Standard.siteの仕様（https://standard.site/docs/verification ）に従い、ドメインのルートに置く。
- publicationがドメインのルートにない場合は、publicationのパスを末尾に付ける。
- テスト用ブログ（`https://ioriayane.relog.tech/test_blog`）の場合
  - 配置場所: `https://ioriayane.relog.tech/.well-known/site.standard.publication/test_blog`
  - 内容: publicationのat-uriだけを書いた平文

### 記事ページ

- 最低限の内容のHTMLを、記事ごとに `https://ioriayane.relog.tech/test_blog/<path>` に置く。
  - Hagoromoの「ブラウザで開く」やリンクカードの連携の確認に使う。
- 内容
  - `<head>` に `<link rel="site.standard.document" href="at://...">` を入れる（ドキュメントの検証用）。
  - `<head>` に `<link rel="site.standard.publication" href="at://...">` を入れる（publicationの発見用のヒント）。
  - タイトル、公開日時、本文

## 今後の検討課題

- `export` で書き出したファイルを `https://ioriayane.relog.tech/` へアップロードする方法。

## ファイル構成

```
tools/standardsitewriter/
  CMakeLists.txt
  main.cpp            コマンドラインの解析、パスワードの入力
  blogcommands.h/cpp  コマンドごとの処理
  blogclient.h/cpp    通信（完了を待って結果を返す）、セッションの更新
  blogrecords.h/cpp   レコードの組み立て、記事ページのHTML（通信しない処理）
  sessionstore.h/cpp  セッションの保存
  lexicons/
    tech/relog/test/blog/entry.json
tests/standardsitewriter_test/
```

- `tools/CMakeLists.txt` に `add_subdirectory(standardsitewriter)` を追加する。
- `main.cpp` 以外は静的ライブラリ（`StandardSiteWriterCore`）にし、ユニットテスト（`tests/standardsitewriter_test`）からも使う。
