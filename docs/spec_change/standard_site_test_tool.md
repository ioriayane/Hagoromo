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
- 主なフィールド（案）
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

## コマンド（案）

ツール名は `standardsitewriter`（`tools/standardsitewriter/`）とする。既存のツールと同じくC++（Qt）で作成し、HagoromoLibを利用する。

```
standardsitewriter blog create --name "Test Blog" --url https://download.relog.tech/test_blog
standardsitewriter entry create --title ... --text file.md [--draft] [--published-at now|+1h|ISO]
        [--tags a,b] [--cover img.png] [--count 30]
standardsitewriter entry publish|update|delete <rkey>
standardsitewriter subscribe <publication at-uri>
standardsitewriter list
standardsitewriter clean
standardsitewriter export --out dir
```

| コマンド | 内容 |
|---|---|
| `blog create` | `site.standard.publication` を作成する |
| `entry create` | 記事を作成する（`--draft` なしなら公開まで行う）。`--count` で一括作成する |
| `entry publish` / `update` / `delete` | 記事の公開、更新、削除 |
| `subscribe` | 読む側のアカウントでpublicationを購読する |
| `list` | テスト用ブログの記事の一覧を表示する |
| `clean` | テスト用ブログの記事（`entry` と対応する `site.standard.document`）をすべて削除する |
| `export` | `.well-known` と記事ページのHTMLを書き出す |

### 異常系のテストデータ

Hagoromoの確認に使うため、以下を作成できるようにする。

- `entry` なしで `site.standard.document` だけを書く。
- 他人のpublicationを名乗る記事を書く（`site` に他のアカウントのpublicationを指定する）。
- `site` がhttpsの単独の記事を書く。
- `textContent` のない記事を書く。

### 認証

- アプリパスワードでログインする。
- ハンドルとパスワードは環境変数または入力で受け取り、ログには出力せず、保存もしない。
- 書く側（テスト用ブログのアカウント）と読む側（Hagoromoで使うアカウント。`subscribe` で使う）を切り替えて使う。

## 検証用のファイル

### `.well-known`

- Standard.siteの仕様（https://standard.site/docs/verification ）に従い、ドメインのルートに置く。
- publicationがドメインのルートにない場合は、publicationのパスを末尾に付ける。
- テスト用ブログ（`https://download.relog.tech/test_blog`）の場合
  - 配置場所: `https://download.relog.tech/.well-known/site.standard.publication/test_blog`
  - 内容: publicationのat-uriだけを書いた平文

### 記事ページ

- 最低限の内容のHTMLを、記事ごとに `https://download.relog.tech/test_blog/<path>` に置く。
  - Hagoromoの「ブラウザで開く」やリンクカードの連携の確認に使う。
- 内容
  - `<head>` に `<link rel="site.standard.document" href="at://...">` を入れる（ドキュメントの検証用）。
  - `<head>` に `<link rel="site.standard.publication" href="at://...">` を入れる（publicationの発見用のヒント）。
  - タイトル、公開日時、本文

## 今後の検討課題

- `export` で書き出したファイルを `https://download.relog.tech/` へアップロードする方法。

## ファイル構成（案）

```
tools/standardsitewriter/
  CMakeLists.txt
  main.cpp
  lexicons/
    tech/relog/test/blog/entry.json
```

- `tools/CMakeLists.txt` に `add_subdirectory(standardsitewriter)` を追加する。
