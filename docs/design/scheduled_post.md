# 予約投稿の仕様

Chronosky API を使って投稿を予約する機能と、予約した投稿を一覧・編集・削除する機能について、API の制約、構成、処理の流れ、画面の動作をまとめる。

- 対象: Hagoromo の開発者
- 状態: 実装済み(OAuth アカウントでの予約・一覧・編集・削除は実際のサーバーで確認済み)。スケジューラの認可(5.4)は実際のサーバーで未確認
- 図は Mermaid で記述している(GitHub 上で表示される)

## 目次

1. [用語](#1-用語)
2. [対応範囲](#2-対応範囲)
3. [Chronosky API](#3-chronosky-api)
4. [構成](#4-構成)
5. [アカウントの条件](#5-アカウントの条件)
6. [予約の作成](#6-予約の作成)
7. [予約一覧](#7-予約一覧)
8. [エラー](#8-エラー)
9. [定数一覧](#9-定数一覧)
10. [テスト](#10-テスト)
11. [運用上の注意](#11-運用上の注意)
12. [制限事項と未確認事項](#12-制限事項と未確認事項)

---

## 1. 用語

| 用語 | 意味 |
|---|---|
| Chronosky | 投稿の予約を受け付け、予約日時に Bluesky へ投稿する外部サービス(<https://chronosky.app/>) |
| 予約 | Chronosky に登録した、未来の日時に投稿する内容。スレッドの予約は親投稿 1 件と子の投稿で構成される |
| プラン | Chronosky の契約プラン。予約できる件数や日数の上限がプランごとに決まっている |
| 利用状況 | `app.chronosky.plan.getUsage` が返すプランの上限(`limits`)と使用量(`usage`) |
| スケジューラの認可 | 予約日時に Chronosky がユーザーの代わりに投稿するための認可。OAuth で Hagoromo に与えるスコープとは別のもので、ユーザーが Chronosky の Web サイトで行う |

---

## 2. 対応範囲

| 項目 | 扱い |
|---|---|
| 対象アカウント | OAuth でログインし、Chronosky のスコープを持つアカウントだけ。パスワード認証のアカウントでは予約できない |
| 予約できる内容 | 本文、投稿言語、自己ラベル、画像、リンクカード、引用、フィード・リストのリンク、リプライ、threadgate、引用禁止 |
| 予約できない内容 | 投票(tokimeki)、長文ポスト(mochott)、postgate のうち引用禁止以外の設定、動画 |
| 画像が多いとき | 1 投稿あたり `min(10, limits.maxImagesPerPost)` 枚に分け、スレッドとして 1 回のリクエストで予約する |
| 一覧の表示 | ダイアログで表示する。カラムは作らない |
| 編集できる項目 | `PENDING` の予約の、先頭の投稿の本文と予約日時だけ |
| スケジューラの認可 | 状態を取得し、未認可や期限切れのときに警告して、認可するページへ案内する。認可そのものは Hagoromo からは行えない |
| 対象外の API | 動画のアップロード、予約リポスト・予約削除(`app.chronosky.action.*`)、`retryFailedPosts` |

通常の投稿で画像を分ける枚数(`EMBED_IMAGES_MAX` = 10)は、予約投稿の追加では変えていない。

---

## 3. Chronosky API

Chronosky API は AT Protocol の XRPC で、ユーザーの PDS を経由して呼び出す。API キーやクライアント登録はない([開発者ドキュメント](https://docs.chronosky.app/ja/developers/)、2026-12-26 時点)。

### 3.1 認証

- 要求スコープ: `include:app.chronosky.authClient?aud=did:web:api.chronosky.app%23scheduler_api`
- 送信先: `https://<ユーザーの PDS>/xrpc/<NSID>`
- ヘッダー: `atproto-proxy: did:web:api.chronosky.app#scheduler_api`(ヘッダーでは `#` をエンコードしない)
- アクセストークンを `api.chronosky.app` に直接送ってはいけない
- ユーザーが Chronosky に未登録だと `403 USER_NOT_REGISTERED` が返る

### 3.2 エンドポイント

| NSID | メソッド | 用途 |
|---|---|---|
| `app.chronosky.plan.getUsage` | GET | プランの上限と使用量を取得する |
| `app.chronosky.media.uploadBlob` | POST | 画像をアップロードする(JPEG/PNG/WebP/GIF、最大 2,000,000 バイト) |
| `app.chronosky.schedule.createPost` | POST | 投稿を予約する。`posts` が 2 件以上ならスレッド |
| `app.chronosky.schedule.listItems` | GET | 予約の一覧を取得する(`kind`, `status`, `page`, `limit`, `month`) |
| `app.chronosky.schedule.getPost` | GET | 予約 1 件を取得する |
| `app.chronosky.schedule.updatePost` | POST | `PENDING` の予約を更新する |
| `app.chronosky.schedule.deletePost` | POST | `PENDING` の予約を削除する |

### 3.3 createPost のリクエスト

```
{
  posts: [{ text, langs?, embed?, labels? }],   // 1〜25件
  scheduledAt: string,                          // ISO 8601、未来の日時
  replyTo?: { root: {uri, cid}, parent: {uri, cid} },
  parentPostId?: string,                        // replyTo と同時指定不可
  threadgateRules?: ThreadgateRule[],           // 最大5件
  disableQuotePosts?: boolean
}
```

- `facets` は送っても無視され、Chronosky が公開時に本文から検出する
- `embed` の `$type`: `app.bsky.embed.images`(1〜4 枚)、`app.bsky.embed.gallery`(5 枚以上)、`app.chronosky.embed.external`(サムネイルは `thumbUrl` で URL を渡す)、`app.bsky.embed.record`、`app.bsky.embed.recordWithMedia`
- `updatePost` の画像は `app.chronosky.schedule.updatePost#imagesEmbed`(1〜10 枚)。`gallery` と `app.chronosky.embed.external` は受け付けない
- 成功時の応答は `{ id, scheduledAt, postCount, schedulerAuthorization? }`。`schedulerAuthorization` は 3.5 を参照

### 3.4 予約日時とプランの制約

| 制約 | 値の取得元 | 違反時のエラー |
|---|---|---|
| 5 分以上先 | FAQ に記載 | `SCHEDULE_TOO_SOON`(400) |
| 予約できる最長日数 | `limits.maxScheduleDays` | `SCHEDULE_DAYS_EXCEEDED`(403) |
| 予約同士の最小間隔 | `limits.scheduleIntervalMinutes` | `SCHEDULE_INTERVAL_VIOLATED`(400) |
| 同時に予約できる件数 | `limits.pendingPostsLimit` | `PENDING_POSTS_LIMIT_EXCEEDED`(429) |
| 30 日ごとの件数 | `limits.monthlyPostsLimit` | `MONTHLY_POSTS_LIMIT_EXCEEDED`(429) |
| 1 投稿の画像枚数 | `limits.maxImagesPerPost` | — |
| スレッドの件数 | `limits.threadPosts`, `limits.threadPostsLimit`(-1 は無制限) | `THREAD_NOT_SUPPORTED`, `THREAD_LIMIT_EXCEEDED` |
| 編集の期限 | 予約時刻の 2 分前まで(FAQ に記載) | — |

- 同時予約数(`pendingPostsCount`)と月間件数(`monthlyPostsCount`)は、どちらも親投稿だけを数える。スレッドは 1 件として数えられる(実際のサーバーで確認済み)
- 429 は回数制限ではなくプランの上限を表すため、再試行しても成功しない
- 予約のステータスは `PENDING`, `EXECUTING`, `COMPLETED`, `FAILED`, `CANCELLED` の 5 種類

### 3.5 スケジューラの認可の状態

`app.chronosky.plan.getUsage` と `app.chronosky.schedule.createPost` の応答に、任意のフィールドとして `schedulerAuthorization` が含まれる([API リファレンス](https://docs.chronosky.app/ja/developers/api-reference#scheduler-authorization)、2026-12-31 時点)。`listItems` と `getPost` の応答には含まれない。

```
schedulerAuthorization?: {
  isAuthorized: boolean,          // 有効な認可があるか
  expiresAt?: string,             // 認可の期限(ISO 8601)。isAuthorized が true のときだけ含まれる
  scopeUpdateRequired?: boolean,  // 一部の機能に必要な権限が足りないか。isAuthorized が true のときだけ含まれる
  authorizationUrl?: string       // 認可できるページ。ユーザーの操作が必要なときだけ含まれる
}
```

- 未認可でも `createPost` は成功し、予約が作成される。エラーコードは返らない
- 予約日時までに認可されれば投稿される。予約日時に未認可のままだと、その予約は `FAILED` になる
- 状態を取得できなかったときは `schedulerAuthorization` 自体が含まれない。これを未認可とみなしてはいけない
- `scopeUpdateRequired` が true でも認可は有効で、足りない権限が必要な機能(動画など)を使う予約だけが失敗する
- `retryFailedPosts` は、認可がなかったために失敗し、予約日時がまだ来ていない予約を `PENDING` に戻す。再認可の後に呼ぶ

---

## 4. 構成

予約の処理は既存の投稿処理(`RecordOperator`)とは分けている。`RecordOperator` の連続投稿や applyWrites の処理と混ざると、既存の投稿処理が壊れやすくなるためである。

```mermaid
flowchart TB
  subgraph QML
    PD["PostDialog.qml<br>予約日時の指定、送信前の上限確認"]
    LD["ScheduledPostListDialog.qml<br>一覧、日時と本文の編集、削除"]
  end
  subgraph app["app (C++)"]
    OP["ScheduledPostOperator<br>画像の分割、UTC 変換、createPost"]
    LM["ScheduledPostListModel<br>listItems、updatePost、deletePost"]
  end
  subgraph lib
    API["AppChronosky* クラス<br>atproto-proxy ヘッダーを付けて送信"]
  end
  subgraph 外部
    PDS["ユーザーの PDS<br>OAuth (DPoP) のトークンとスコープを検証"]
    CS["api.chronosky.app<br>予約を保存し、予約日時に投稿する"]
  end
  PD --> OP
  LD --> LM
  LD --> OP
  OP --> API
  LM --> API
  API --> PDS
  PDS -- 転送 --> CS
```

`ScheduledPostListDialog.qml` は、利用状況の表示と編集時の日時の確認に `ScheduledPostOperator` を使う。

### 4.1 ファイル

| 区分 | ファイル | 内容 |
|---|---|---|
| Lexicon | `scripts/lexicons/app.chronosky.*.json` | Chronosky の Lexicon。AT Protocol 公式ではない拡張なので `1stparty/` ではなく `scripts/lexicons/` に置く |
| lib(生成) | `lib/atprotocol/lexicons.h`, `lexicons_func*.cpp` | `scripts/defs2struct.py` で生成した構造体と `copy*()` 関数 |
| lib(生成) | `lib/atprotocol/app/chronosky/` | `getUsage`, `listItems`, `getPost`, `deletePost` の API クラス |
| lib(手書き) | `lib/extension/app/chronosky/` | `createPost`, `updatePost`, `uploadBlob` の API クラス |
| lib | `lib/account/authorization.cpp`, `lib/account/oauth/oauth-client-metadata.json` | OAuth の要求スコープ |
| lib | `lib/atprotocol/accessatprotocol.h`, `lib/account/accountmanager.cpp` | `AccountScope::Chronosky` と、その判定 |
| app | `app/qtquick/account/accountlistmodel.*` | `AllowedChronoskyRole` |
| app | `app/qtquick/operation/scheduledpostoperator.*` | 予約の作成と利用状況の取得 |
| app | `app/qtquick/chronosky/scheduledpostlistmodel.*` | 予約一覧のモデル |
| QML | `app/qml/controls/ScheduleDateTimePicker.qml` | 予約日時の入力部品 |
| QML | `app/qml/dialogs/PostDialog.qml` | 予約ボタンと予約日時のポップアップ |
| QML | `app/qml/dialogs/ScheduledPostListDialog.qml` | 予約一覧ダイアログ |
| QML | `app/qml/parts/SideBar.qml`, `app/qml/main.qml` | 予約一覧を開くボタンと、ダイアログの接続 |
| テスト | `tests/chronosky_test/` | API クラス、`ScheduledPostOperator`、`ScheduledPostListModel` のテスト |

### 4.2 API クラス

`defs2struct.py` で生成できるものは生成し、正しく生成できないものだけを `lib/extension/app/chronosky/` に手書きしている。`defs2struct.py` の `rawHttpHeader` に `app.chronosky.` を登録してあるので、生成されたクラスには `atproto-proxy` ヘッダーが自動で付く。

| クラス | NSID | 置き場所 |
|---|---|---|
| `AppChronoskyPlanGetUsage` | `app.chronosky.plan.getUsage` | `lib/atprotocol/app/chronosky/plan/`(生成) |
| `AppChronoskyScheduleListItems` | `app.chronosky.schedule.listItems` | `lib/atprotocol/app/chronosky/schedule/`(生成) |
| `AppChronoskyScheduleGetPost` | `app.chronosky.schedule.getPost` | `lib/atprotocol/app/chronosky/schedule/`(生成) |
| `AppChronoskyScheduleDeletePost` | `app.chronosky.schedule.deletePost` | `lib/atprotocol/app/chronosky/schedule/`(生成) |
| `AppChronoskyScheduleCreatePost` | `app.chronosky.schedule.createPost` | `lib/extension/app/chronosky/`(手書き) |
| `AppChronoskyScheduleUpdatePost` | `app.chronosky.schedule.updatePost` | `lib/extension/app/chronosky/`(手書き) |
| `AppChronoskyMediaUploadBlob` | `app.chronosky.media.uploadBlob` | `lib/extension/app/chronosky/`(手書き) |

- `createPost` と `updatePost` は、配列や共用体の入力を生成するとコンパイルできないコードになるため、`skip_api_class_id` に登録して手書きしている。`uploadBlob` はバイナリを送るため手書きしている
- `AppChronoskyScheduleCreatePost::makeThreadPostJsonObject()` は、`ChronoskyThreadPostData`(本文、言語、自己ラベル、画像、リンクカード、引用)から `threadPostInput` の JSON を作る。`facets` は含めない
- `AppChronoskyMediaUploadBlob` は `ImageCompressor` で画像を 2,000,000 バイト以下に圧縮する。`AccessAtProtocol::postWithImage()` は `appendRawHeader()` のヘッダーを付けて送る
- `schedulerAuthorization`(3.5)は `app.chronosky.plan.getUsage#schedulerAuthorization` として定義し、`app.chronosky.schedule.createPost` の応答からはこれを参照する。`ScheduledPostOperator` は、どちらの応答でも `replyJson()` にこのキーがあるかを確かめてから `copySchedulerAuthorization()` で読む(生成された構造体だけでは、キーがなかったのか未認可なのかを区別できないため)
- エラーの応答はトップレベルの `error` と `message` なので、`errorCode()` / `errorMessage()` で取り出す。`limit` と `current` は `replyJson()` から読む
- `AtProtocolType::AppChronosky*` の名前空間と `AtProtocolInterface::AppChronosky*` のクラスは名前が同じなので、両方を `using namespace` しない。モデルでは型を `typedef` して使う

---

## 5. アカウントの条件

### 5.1 スコープの判定

- `Authorization::defaultScopes()` と `oauth-client-metadata.json` の `scope` に、3.1 のスコープを含めている
- `AccountManager::allowedChronoskyScope()` がアカウントのスコープ文字列を確認し、`getAccountScope()` が `AccountScope::Chronosky` を付け外しする。パスワード認証のアカウントには付けない
- QML は `AccountListModel` の `AllowedChronoskyRole` で判定する

### 5.2 既存ユーザーの再ログイン

OAuth でログイン済みのアカウントは、トークンを更新してもスコープが増えない。`AccountScope::Chronosky` がないアカウントで予約ボタンを押すと、次のメッセージが表示される。利用者はアカウント管理画面から再ログインする。

| 状態 | エラーコード | メッセージ |
|---|---|---|
| パスワード認証 | `ScheduledPostOAuthOnly` | Scheduled posts are available only for accounts logged in with OAuth. |
| スコープがない | `ChronoskyScopeMissing` | Scheduling a post requires permission to use Chronosky. Please log in to this account again. |

### 5.3 Chronosky への登録

スコープがあっても、ユーザーが Chronosky に登録していなければ予約できない。`getUsage` または予約の送信で `USER_NOT_REGISTERED` が返ると、登録を案内するダイアログが表示される。利用者が OK を押すと `https://chronosky.app/` がブラウザで開く。

### 5.4 スケジューラの認可

Chronosky に登録していても、スケジューラを認可していなければ予約した投稿は失敗する(3.5)。認可は利用者が Chronosky の Web サイトで行うため、Hagoromo は状態を表示して、認可するページへ案内する。

確認の順序は、5.1 のスコープ、5.3 の登録、スケジューラの認可の順にする。Chronosky に登録していないと `getUsage` が 403 を返すため、未登録と未認可の案内が同時に出ることはない。

#### 状態の保持

`ScheduledPostOperator` が、`getUsage` と `createPost` の応答に含まれる `schedulerAuthorization` を保持する。後に受け取った応答の値で上書きする。

| プロパティ | 内容 |
|---|---|
| `schedulerAuthorizationKnown` | 直前の応答に `schedulerAuthorization` があったか |
| `schedulerAuthorized` | `isAuthorized`。`schedulerAuthorizationKnown` が false のときは true として扱う |
| `schedulerAuthorizationExpiresAt` | `expiresAt` をローカル時刻にした `QDateTime`。ないときは無効な値 |
| `schedulerAuthorizationUrl` | 案内するページの URL(下記) |

- `schedulerAuthorization` がない応答を受け取ったときは、`schedulerAuthorizationKnown` を false にする。状態が分からないので警告は表示しない
- `scopeUpdateRequired` は保持しない。足りない権限で失敗するのは動画などを使う予約だけで、Hagoromo は動画を予約できないため
- `clear()` では認可の状態を消さない(`setAccount()` でアカウントを変えたときに消す)

#### 案内するページ

- `authorizationUrl` が `https://` で始まるときは、その URL を使う
- `authorizationUrl` がない、または `https://` で始まらないときは、`https://chronosky.app/` を使う

#### 確認

`ScheduledPostOperator::checkSchedulerAuthorization(scheduled_at)` が、警告があればコードを、なければ空文字を返す。6.3 のエラーとは別のもので、送信は止めない。

| コード | 条件 |
|---|---|
| (空文字) | `schedulerAuthorizationKnown` が false |
| `SchedulerNotAuthorized` | `isAuthorized` が false |
| `SchedulerAuthorizationExpiresBeforeSchedule` | `expiresAt` が有効で、`scheduled_at` より前 |
| (空文字) | 上記のどれにも当てはまらない |

`checkMessage(code)` が、6.3 のコードと同じようにメッセージに変える。

| コード | メッセージ |
|---|---|
| `SchedulerNotAuthorized` | Chronosky's scheduler is not authorized. Scheduled posts will fail unless you authorize it before the scheduled time. |
| `SchedulerAuthorizationExpiresBeforeSchedule` | The scheduler authorization expires on %1, before the scheduled time. Please renew it on Chronosky. |

#### 表示する場所

| 場所 | 表示 | 詳細 |
|---|---|---|
| 投稿ダイアログの予約日時ポップアップ | 警告と「認可する」ボタン | 6.2 |
| 予約が完了したときのメッセージ | 予約したことと警告、「Chronosky を開く」ボタン | 6.2 |
| 予約一覧ダイアログ | 一覧の上に警告と「認可する」ボタン | 7.2 |

「認可する」ボタンを押すと、案内するページをブラウザで開く。ブラウザから戻ってアプリが前面に来たら(`Qt.application.state` が `Qt.ApplicationActive` になったら)、`loadUsage()` で状態を取り直す。mochott の連携と同じ方法である。

---

## 6. 予約の作成

### 6.1 シーケンス

```mermaid
sequenceDiagram
  actor U as 利用者
  participant PD as PostDialog.qml
  participant OP as ScheduledPostOperator
  participant CS as Chronosky(PDS 経由)
  U->>PD: 予約ボタンを押す
  PD->>PD: checkChronoskyAccount()
  PD->>OP: setAccount() / loadUsage()
  OP->>CS: plan.getUsage
  CS-->>OP: limits, usage, schedulerAuthorization
  opt 未認可、または予約日時より前に認可の期限が切れる
    PD-->>U: 警告と「認可する」ボタンを表示(5.4)
  end
  U->>PD: 日時を選んで「設定」を押す
  PD->>PD: scheduledAt を保持、投稿ボタンが「予約」になる
  U->>PD: 「予約」を押す
  PD->>OP: clear() / set*() / setScheduledAt() / schedule()
  loop 画像ごと
    OP->>CS: media.uploadBlob
  end
  OP->>CS: schedule.createPost
  CS-->>OP: 予約の id, schedulerAuthorization
  OP-->>PD: finished(true, id, scheduledAt)
  PD-->>U: ダイアログを閉じ、予約日時を含むメッセージを表示(未認可なら警告と「Chronosky を開く」ボタンも)
```

### 6.2 投稿ダイアログ

- ツールバーの予約ボタン(`schedule.png`)を押すと、予約日時のポップアップが開く。ポップアップを開くたびに `getUsage` で利用状況を取得する
- 予約日時の初期値は、予約中ならその日時、そうでなければ現在から 10 分後以降で最初の 5 分単位の時刻
- ポップアップの内容:
  - `ScheduleDateTimePicker`: 日付は `CalendarPicker`、時と分は `SpinBox` で選ぶ。分は 5 分単位
  - 利用状況: `Plan: %1, Scheduled: %2/%3, This month: %4/%5`
  - 6.3 の確認で問題があるときのメッセージ(赤字)
  - 5.4 の `checkSchedulerAuthorization()` の警告と「認可する」ボタン(警告があるときだけ)。予約日時を変えるたびに確認し直す。警告があっても「設定」ボタンは無効にしない
  - ボタン: 「予約一覧」「解除」(予約中のときだけ)「キャンセル」「設定」(確認に問題がないときだけ有効)
- 予約日時を設定している間は、予約ボタンに `MM/dd hh:mm` 形式の日時を表示し、投稿ボタンの文言を「予約」に変える
- 投票を設定しているときは予約ボタンを無効にする。予約中は投票ボタンを無効にする
- 予約中に本文が 300 文字を超えると、長文ポストは予約できないことを表示し、投稿ボタンを無効にする
- 投稿ボタンを押すと、予約中なら `submitScheduledPost()`、そうでなければ従来の `submitPost()` を呼ぶ
- 予約が完了すると、ダイアログを閉じ、メイン画面に「%1に投稿を予約しました。」を表示する
  - `createPost` の応答で `checkSchedulerAuthorization()` が警告を返したときは、メッセージの後ろに警告の文言を続け、「Chronosky を開く」と「閉じる」のボタンを持つダイアログにする。「Chronosky を開く」を押すと、5.4 の案内するページを開く
  - 投稿ダイアログは閉じるので、`scheduled(account_uuid, scheduled_at, warning, authorization_url)` シグナルで警告の文言と URL を `main.qml` に渡す。警告がないときは空文字
- 進捗は通常の投稿と同じ通知領域に表示する

### 6.3 送信前の確認

`ScheduledPostOperator::checkSchedule(scheduled_at, image_count)` が、問題があればエラーコードを、なければ空文字を返す。上から順に確認し、最初に該当したコードを返す。

| コード | 条件 | 利用状況が必要 |
|---|---|---|
| `ScheduleNotSet` | 予約日時が無効 | いいえ |
| `ScheduleTooSoon` | 現在から 5 分未満 | いいえ |
| `ScheduleDaysExceeded` | `maxScheduleDays` 日より先 | はい |
| `ThreadLimitExceeded` | 分割後の投稿が 25 件を超える | いいえ |
| `PendingPostsLimitExceeded` | `pendingPostsCount + pendingRepostsCount` が `pendingPostsLimit` 以上 | はい |
| `MonthlyPostsLimitExceeded` | `monthlyPostsCount` が `monthlyPostsLimit` 以上 | はい |
| `ThreadNotSupported` | 分割でスレッドになり、`threadPosts` が false | はい |
| `ThreadLimitExceeded` | 分割後の投稿が `threadPostsLimit` を超える | はい |

- 上限が 0 以下の項目は確認しない
- 利用状況を取得できていないときは、利用状況が必要な確認を省き、Chronosky 側の確認に任せる
- `checkScheduledTime(scheduled_at)` は、予約日時に関する 3 つ(`ScheduleNotSet`, `ScheduleTooSoon`, `ScheduleDaysExceeded`)だけを確認する。予約一覧の編集で使う
- `checkMessage(code)` がコードを表示用のメッセージに変える
- スケジューラの認可は、ここでは確認しない。送信を止めない警告なので、5.4 の `checkSchedulerAuthorization()` で別に確認する

### 6.4 投稿内容の変換

| Hagoromo の設定 | Chronosky に送る値 |
|---|---|
| 本文 | `posts[].text`。facets は作らない |
| 投稿言語 | `posts[].langs` |
| 自己ラベル | `posts[].labels`(`com.atproto.label.defs#selfLabels`) |
| 画像 1〜4 枚 / 5 枚以上 | `app.bsky.embed.images` / `app.bsky.embed.gallery` |
| リンクカード | 画像がないとき、`app.chronosky.embed.external`。サムネイルは http(s) の URL のときだけ `thumbUrl` に入れ、blob はアップロードしない |
| 引用 | `app.bsky.embed.record`。画像もあるときは `app.bsky.embed.recordWithMedia` |
| フィード・リストのリンク | 引用がないとき、`app.bsky.embed.record` |
| リプライ | `replyTo`(`root`, `parent`) |
| threadgate | `threadgateRules`(`#mentionRule`, `#followerRule`, `#followingRule`, `#listRule`) |
| threadgate の「誰もリプライできない」 | 空の `threadgateRules`(ドキュメントに記載はないが、実際の予約で確認済み) |
| postgate の引用禁止 | `disableQuotePosts: true` |
| 予約日時 | ローカル時刻を UTC の ISO 8601 に変換して `scheduledAt` |

### 6.5 画像の分割

- 1 投稿あたりの枚数は `min(EMBED_IMAGES_MAX, limits.maxImagesPerPost)`。利用状況を取得できていないときは `EMBED_IMAGES_MAX`
- 枚数を超えると、画像を先頭から順に分けて `posts` 配列を作り、1 回の `createPost` でスレッドとして予約する
- 本文の番号は通常の投稿で画像が多いときと同じ書式にする。1 件目は `本文\n(1/N)`、2 件目以降は `(i/N)`
- 引用とリンクカードは 1 件目にだけ付ける。リンクカードは画像がないときだけ付ける
- 投稿言語と自己ラベルはすべての投稿に付ける

---

## 7. 予約一覧

### 7.1 ScheduledPostListModel

- `listItems` を `kind=POST`、1 ページ 20 件で呼ぶ。`getLatest()` で最初のページを、`getNext()` で続きを読み込む
- `status` プロパティで絞り込む(初期値は `PENDING`)

| ロール | 内容 |
|---|---|
| `scheduledPostId` | 予約の id(QML の `id` と衝突するため、ロール名を変えている) |
| `text` | 先頭の投稿の本文 |
| `scheduledAt` | 予約日時(ローカル時刻の文字列) |
| `scheduledAtDateTime` | 予約日時(編集用の `QDateTime`) |
| `status` | ステータス |
| `errorMsg` | 失敗したときのエラーメッセージ |
| `imageThumbs` | 先頭の投稿の画像のサムネイル URL |
| `imageCount` | スレッド全体の画像の枚数 |
| `threadCount` | スレッドの件数(`children` の件数 + 1) |
| `langs` | 投稿言語 |
| `editable` | `PENDING` で、予約時刻の 2 分前より前なら true |

- `update(id, text, scheduled_at)`: `updatePost` を呼ぶ。本文が空、または日時が無効な項目は送らない。成功すると該当する行が更新される
- `remove(id)`: `deletePost` を呼ぶ。成功すると該当する行が削除される

### 7.2 ScheduledPostListDialog

- 開く場所は 2 つ
  - サイドバーの予約一覧ボタン(`schedule.png`)。メインアカウントを選んだ状態で開く
  - 投稿ダイアログの予約日時ポップアップの「予約一覧」ボタン。投稿ダイアログで選んでいるアカウントで開く
- 上部にアカウントの選択と、ステータスのタブ(予約中 `PENDING` / 失敗 `FAILED` / 投稿済み `COMPLETED`)を置く
- 選んだアカウントで予約できないときは、一覧の代わりに 5.2 のメッセージを表示する
- 一覧の上に、5.4 の警告と「認可する」ボタンを表示する(警告があるときだけ)。予約日時を特定できないため、`checkSchedulerAuthorization()` には無効な日時を渡し、未認可かどうかだけを確認する。一覧はそのまま表示する
- 各行の表示:
  - 予約日時、本文、`FAILED` のときは `errorMsg`(赤字)
  - 画像のサムネイルを先頭から 4 枚まで横に並べる。5 枚以上あるときは、4 枚目に残りの枚数(`imageCount - 4`)を「+8」の形式で重ねる
  - 画像の枚数と、スレッドの 2 件目以降の件数
  - `PENDING` の行には編集ボタンと削除ボタン。編集ボタンは `editable` が false のとき無効
- 一覧の末尾までスクロールすると、続きを読み込む
- 下部に利用状況(`Plan: %1, Scheduled: %2/%3, This month: %4/%5`)と、「閉じる」「再読み込み」ボタンを置く

### 7.3 編集

- 編集ボタンを押すと、本文の `TextArea` と `ScheduleDateTimePicker` を持つダイアログが開く
- 予約日時は `checkScheduledTime()` で確認する。予約数の上限は確認しない(既存の予約の変更で件数は増えないため)
- 本文を変えていないときは、本文を送らない
- 編集できるのは先頭の投稿の本文と予約日時だけ。画像、リンクカード、引用、threadgate を変えたいときは、利用者が予約を削除して作り直す
- スレッドの予約で先頭の投稿を編集しても、2 件目以降を含めて予約どおりに投稿される(実際のサーバーで確認済み)

### 7.4 削除

削除ボタンを押すと確認ダイアログが表示される。利用者が「削除」を押すと `deletePost` が呼ばれ、成功すると利用状況が再取得される。

---

## 8. エラー

| 発生元 | 表示 |
|---|---|
| `USER_NOT_REGISTERED` | Chronosky への登録を案内するダイアログ(5.3) |
| 429 系(`*_LIMIT_EXCEEDED`) | Chronosky のメッセージに `(current/limit)` を付けて表示する。再試行ボタンは表示しない |
| その他の Chronosky のエラー | Chronosky のメッセージを、そのアカウントのエラーとして表示する |
| 送信前の確認(6.3) | 送信せず、ポップアップまたは編集ダイアログに赤字で表示する |
| スケジューラの未認可(5.4) | エラーではないので送信する。ポップアップ、予約完了のメッセージ、予約一覧に警告を表示する |

`ScheduledPostOperator::makeErrorMessage(message, reply_json)` が、応答に `limit` と `current` があるときに ` (current/limit)` を付ける。

---

## 9. 定数一覧

| 定数 | 値 | 定義場所 |
|---|---|---|
| `ScheduledPostOperator::SCHEDULE_MIN_SECONDS` | 300(5 分) | `scheduledpostoperator.h` |
| `ScheduledPostOperator::EMBED_IMAGES_MAX` | 10 | `scheduledpostoperator.h` |
| `ScheduledPostOperator::THREAD_POSTS_MAX` | 25 | `scheduledpostoperator.h` |
| `ScheduledPostListModel::EDIT_DEADLINE_SECONDS` | 120(2 分) | `scheduledpostlistmodel.h` |
| `ScheduledPostListModel::PAGE_SIZE` | 20 | `scheduledpostlistmodel.h` |
| 一覧のサムネイルの表示枚数 | 4 | `ScheduledPostListDialog.qml` |
| `ScheduleDateTimePicker` の分の刻み | 5 分 | `ScheduleDateTimePicker.qml` |

---

## 10. テスト

`tests/chronosky_test/` で、`tests/common/webserver` のモックサーバーが Chronosky の応答を返す。URL は `http://127.0.0.1:` を使う。応答の HTTP ステータスは、応答ファイルと同じ場所の `.status` ファイルで指定する。

| 対象 | 確認する内容 |
|---|---|
| 各 API クラス | `atproto-proxy` ヘッダーの値、送信先のパス、メソッド |
| `AppChronoskyPlanGetUsage` | `limits` と `usage` の各値を読み取れる |
| `AppChronoskyMediaUploadBlob` | `Content-Type` と、返された `blob` の `ref.$link` |
| `ScheduledPostOperator` | 送信した JSON が `data/` の期待値と一致する(テキストのみ、言語、自己ラベル、画像、画像の分割、リンクカード、引用、リプライ、threadgate、引用禁止) |
| `ScheduledPostOperator` | `maxImagesPerPost` に合わせて画像がスレッドに分かれる |
| `ScheduledPostOperator` | `scheduledAt` が UTC の ISO 8601 に変換される |
| `ScheduledPostOperator` | 6.3 の各コードを返す条件 |
| `ScheduledPostOperator` | エラーの応答で `errorOccurred` のコードとメッセージが正しい |
| `ScheduledPostOperator` | `getUsage` と `createPost` の応答(認可済み、未認可、`schedulerAuthorization` なし)から 5.4 のプロパティを読み取れる。`authorizationUrl` がない、または https でないときは `https://chronosky.app/` になる |
| `ScheduledPostOperator` | `checkSchedulerAuthorization()` が 5.4 の各コードを返す条件 |
| `ScheduledPostListModel` | 一覧の読み込み、ページング、ステータスの絞り込み、更新と削除の後の行 |
| `ScheduledPostListModel::isEditable` | ステータスと編集期限による判定 |

UI は、OAuth アカウントで予約、一覧、編集、削除を実際に行って確認した。

---

## 11. 運用上の注意

- `client_id` は `https://oauth.hagoromo.relog.tech/oauth-client-metadata.json`。認可サーバーはこの JSON の `scope` にないスコープを拒否するため、公開中のファイルを更新しないまま新しいスコープを要求するアプリを配布すると、すべての OAuth ログインが失敗する。スコープを変えるときは、公開中のファイルを先に更新する
- Chronosky は Cloudflare を使っているため、機械的な連続アクセスはブロックされる可能性がある。開発時に実際の API を繰り返し呼ばない
- Chronosky の利用規約の本文は未確認。リクエスト回数の制限とサードパーティのクライアントからの利用については、開発者に問い合わせ、明確な制限はないとの回答を得ている

---

## 12. 制限事項と未確認事項

- Chronosky はプロプライエタリの外部サービスである。API の仕様が変わったときに対応できるよう、応答の未知のフィールドは無視する
- 予約一覧の編集は先頭の投稿だけが対象。スレッドの 2 件目以降を `listItems` の `children[].id` で `updatePost` に渡して編集できるかは未確認
- 予約リポスト・予約削除、動画、失敗した予約の再試行には対応していない。`retryFailedPosts` を使うと、認可がなくて失敗した予約を再認可の後に `PENDING` に戻せる(3.5)ので、予約一覧の「失敗」タブから呼べるようにすることを検討できる
- `schedulerAuthorization` の応答は、ドキュメントの型定義だけをもとに実装している。未認可のときの実際の応答(`authorizationUrl` の有無と値)は未確認
- 認可がなくて失敗した予約の `errorMsg` の文言は未確認
