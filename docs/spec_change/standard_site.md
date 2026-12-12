# Standard.site対応

Standard.siteのデータの取り扱いを検討しています。
Standard.siteはAT Protocolで長文コンテンツを公開するための共通語彙です。
詳細は https://standard.site/ を参照してください。


## プランA

プロフィールビューに、該当アカウントが所有しているドキュメントの一覧をポストのように表示します。

### 表示内容案

- タイトル
- 投稿日と更新日（過去日付で投稿される可能性があるため、ソートは更新日で行う）
- どこのサイト（site.standard.publication）で公開しているか
- 本文（例えば先頭の500文字）


### 詳細など

- プロフィールのフォロイー、フォロワーの段にボタンを追加してタブを作ります。
- 公開済みのデータのみ表示します。
- カラムにポストのように一覧表示した状態で全文が見れる必要はありません。
  どういった記事が公開されているかを一覧表示するのが目的です。
- ポップアップで全文を表示する機能を検討したいです。
  ポップアップでの全文表示については通常のフィードのカラムでStandardsite対応したリンクカードから外部ブラウザにいきなり飛ぶのではなくいったん羽衣ないで表示するフローにも使いたいです。

## プランB

羽衣を使用しているユーザーアカウントが所持している購読情報（site.standard.graph.subscription）を元に
ドキュメントをカラムにポストのように一覧表示します。
RSSリーダーのようなイメージです。

### 詳細など

- Followingなどのようにカラムとして追加できます。

### アイデアと課題

購読情報をベースにしたFollowingのタイムラインのようにドキュメントを取得できるエンドポイントはないはずです。

アイデア1
- 初回のみ購読しているサイトのドキュメントを順番に読み込み、その後はリアルタイムフィードの仕組みで補完する。
- 購読数が多いと非常に重くなる

アイデア2
- 既存のAppViewや目的にあった仕組みを探して使用する

アイデア3
- 独自のAppViewを作成する

## 実装検討（プランA）

プランAを実装しつつ、プランBへ拡張しやすい構成にする。

### 決定事項

- 「公開済み」は `publishedAt` が現在時刻以前のドキュメントとする。
  - Standard.siteには下書きを表すフィールドがないため。
  - `.well-known/site.standard.publication` による検証は将来の拡張とする。
- 投稿タブ上部のWhiteWind / Linkatの一覧（BlogEntryListView）にはStandard.siteのドキュメントを混ぜない。新しいタブでのみ表示する。
- 全文表示はモードレスのダイアログにする。
  - ドラッグ＆ドロップでの移動とサイズ変更に対応する。
  - 2つ目以降を開いたときは、同じダイアログの中でタブ表示する。

### 前提

- Lexicon（`site.standard.document` / `publication` / `graph.subscription` / `graph.recommend` / `theme.*`）は `1stparty/atproto/packages/bsky/lexicons/site/standard/` にある。
  - `scripts/defs2struct.py` の対象パスには含まれていないため、現状は型が生成されていない。
- `site.standard.document` の要点
  - 必須は `site` / `title` / `publishedAt`。
  - `site` は publication の `at://`、または単独ドキュメントの `https://`。
  - 本文の平文は `textContent`（任意）。`content` はサービス独自の open union。
  - 正規URLは publication の `url`（または `site` の https）と `path` を結合して作る。
- `app.bsky.embed.external` に `associatedRefs` / `viewArticle` などが追加されている。`app.bsky.embed.getEmbedExternalView` はlibに生成済み。
  - リンクカードからの連携に利用できる。

### lib層

- `site.standard.*` のlexiconを `scripts/lexicons/` にコピーする。
  - `defs2struct.py` の `metatype` に `SiteStandardDocument::Main` / `SiteStandardPublication::Main` / `SiteStandardGraphSubscription::Main` を追加して再生成する。
  - `content` / `links` は refs が空の union のため、生成結果を確認する。
- `ComAtprotoRepoListRecordsEx` に以下を追加する。
  - `listStandardDocuments()`
  - `listStandardSubscriptions()`（プランB用）
- PublicationResolver（新規）
  - 入力は publication の at-uri。出力は publication のレコード。
  - 所有者のPDSを解決したうえで `getRecord` で取得し、at-uri単位でキャッシュする。
  - プランAではサイト名とアイコンの表示に使う。プランBでは購読先の解決に共用する。
- ドキュメントURLの組み立て関数（static、テスト対象）
  - `site` が `at://` の場合と `https://` の場合、末尾スラッシュあり、`path` なしを扱う。

### モデル

`StandardDocumentListModel` を新規に作成する（BlogEntryListModelとは分ける）。

- 内部データは `StandardDocumentItem { uri, cid, did, SiteStandardDocument::Main }` とし、取得方法に依存させない。
  - listRecordsの結果も、プランBのJetstreamイベントも同じ型に変換して投入する。
- 取得処理はSourceとして分離する。
  - プランA: `AuthorDocumentSource`（対象DIDのlistRecords）
  - プランB: `SubscriptionDocumentSource`、リアルタイム取得用のSourceを追加する。
- 並び順は `updatedAt`（なければ `publishedAt`）の降順とし、挿入時に正しい位置へ差し込む。uriで重複を除く。
  - listRecordsはrkey順のため、ページングと更新日順は一致しない。読み込み済みの範囲で並べ替えて表示する。
- 主なロール
  - `uri` / `title` / `publishedAt` / `updatedAt` / `publicationName` / `publicationIcon` / `permalink`
  - `preview`（`textContent` の先頭500文字、なければ `description`）
  - `coverImage` / `tags` / `bskyPostUri`

### UI

- `ProfileTabBar.qml` のフォロー / フォロワーの段に3つ目のボタンを追加する（`value: 9`）。
  - `ProfileView.qml` の SwipeView の末尾に一覧ビューを追加する。
- `StandardDocumentListView.qml` と `StandardDocumentDelegate.qml` はProfileViewに依存しない部品にする。プランBのカラムでも再利用する。
  - 外部へのシグナルは `requestViewDocument(uri)` / `requestViewProfile(did)` など。

### 全文表示ダイアログ

- モードレスで表示する。
  - PostDialog（`modal: false` / `closePolicy: Popup.NoAutoClose`、位置をSettingsに保存）を参考にする。
  - タイトル部分のドラッグで移動する。端や角のドラッグでサイズを変更する。
  - 位置とサイズは保存し、次回の表示に使う。
- ダイアログは1つだけ持つ。開いている状態で別のドキュメントを開くと、タブを追加して切り替える。
  - 同じuriがすでに開いている場合は、そのタブをアクティブにする。
  - 各タブに閉じるボタンを付ける。最後のタブを閉じるとダイアログも閉じる。
- 入力は document の at-uri のみとする。
  - ダイアログ側で `getRecord` と PublicationResolver を呼んで内容を取得する。
  - リンクカードから開く場合も、uriを渡すだけで済む。
  - 取得は `SingleDocumentSource`（uri指定で1件取得するSource）を使い、`StandardDocumentListModel` を継承した `StandardDocumentModel` で表示用のデータを作る。一覧と同じロールを使える。
- 表示する内容
  - タイトル、サイト名、投稿日と更新日、カバー画像、`textContent` の全文
  - 「ブラウザで開く」ボタン
  - 「Blueskyのスレッドを開く」ボタン（`bskyPostRef` がある場合）
- `content` は扱わない。`textContent` がない場合は `description` を表示し、ブラウザで開くよう誘導する。
- 呼び出し経路は ProfileView → カラム → main.qml とし、main.qml がダイアログを1つ保持する。
  - 「Blueskyのスレッドを開く」は、ドキュメントを開いたカラムにスレッドを表示する。

### リンクカードからの連携

- 次の順でドキュメントのuriを探し、見つかればダイアログを開く。
  1. ポストのビュー（AppViewの応答）の `external.associatedRefs` から `site.standard.document` を探す。
  2. 見つからなければ、ポストのレコードの `external.associatedRefs` から探す。
- 見つからなければ、従来どおり外部ブラウザで開く。
  - `getEmbedExternalView` はドキュメントのat-uri（`canonicalUri` / `uris`）を渡さないと空を返し、URLだけからは探せないため使わない。
  - リンク先のHTMLの `<link rel="site.standard.document">` を取得して探す方法は、リンクを開くたびに通信が発生するため見送る。
- `AtpAbstractListModel::ExternalLinkRoles` にドキュメントのuriを返すロール（`externalLinkStandardDocumentUri`）を追加する。
- `associatedRefs` はポストの作成者が自由に指定できるため、リンク先と無関係なドキュメントを指している可能性がある。
  - ダイアログにリンクカードのURLを渡し、ドキュメントのURL（permalink）と一致しない、または確認できない場合は注意と両方のURLを表示する。
  - 比較ではスキーム（http/https）、ホストの大文字小文字、既定のポート、末尾のスラッシュ、クエリ、フラグメントの違いを無視する。

### プランBへの見通し

- アイデア1は、Jetstreamの `dids` で受信するDIDを絞り込めるため、負荷をかなり抑えられる見込み。
  1. 購読レコードから publication の所有者DIDを集める。
  2. 所有者ごとに最新の数件だけを、同時実行数を制限して listRecords で取得する。
  3. 以降は Jetstream（`network.bsky.jetstream.subscribeEvents` の `collections=site.standard.document` と `dids`）で補完する。
  4. 受け取ったドキュメントのうち、`site` が購読中の publication と一致するものだけを残す。
  - 既存の `FirehoseReceiver` はポスト用のselectorが前提のため、別の受信経路か拡張が必要。
- アイデア2: Bluesky AppViewはStandard.siteを取り込み始めている（`subscriptionCount` など）。ただし、購読ベースでドキュメント一覧を返すエンドポイントは現時点のlexiconにはない。
  - Sourceを分離しておけば、将来エンドポイントが出たときに追加しやすい。
- カラムは `FeedComponentType` に新しい値（例: 11）を追加し、一覧ビューを再利用する。

### 作業の分割（PR単位）

1. lexiconの追加と再生成、`listRecordsEx`、URL組み立て関数、テスト
2. `StandardDocumentListModel` と PublicationResolver、テスト（`tests/standardsite_test/`）
3. プロフィールタブのUIと翻訳の更新
4. 全文表示ダイアログ（モードレス、タブ表示）
5. リンクカードからの連携
6. プランB
   1. 購読情報からドキュメントを取得するSourceとカラム（カラム追加、更新、続きの読み込み、自動更新）
   2. Jetstreamによるリアルタイムの補完

### プランBの実装（作業分割6-1）

- `SubscriptionDocumentSource`（`lib/standardsite/`）
  - 自分のPDSから `site.standard.graph.subscription` を取得し、publicationのat-uriを所有者DIDごとにまとめる（最大10ページ）。
  - 所有者ごとにPDSを解決し、`site.standard.document` を最新10件ずつ `listRecords` で取得する（認証なし、同時に4所有者まで）。
  - 所有者のリポジトリにあっても、`site` が購読中のpublicationと一致しないドキュメントは除外する（他人のpublicationを名乗るドキュメント対策）。
  - PDSを解決できない、または取得に失敗した所有者は飛ばし、ほかの所有者の取得は続ける。
    - 失敗した所有者は、次の自動更新で先頭から取得し直して続きの取得位置を得る。
    - 取得に失敗したときは解決済みのPDSを捨て、次回はDIDから解決し直す（PDSを移行した所有者への対応）。
  - 続きの読み込みは、cursorが残っている所有者だけを再度取得する。
  - 取得し直したときは世代番号で前回の取得結果を捨てる。
- `SubscriptionDocumentListModel`（`app/qtquick/standardsite/`）
  - `StandardDocumentListModel` の派生で、`autoLoading` と `loadingInterval` を持つ。
  - 自動更新では一覧を消さずに新しいドキュメントを並び順どおりに追加する。
    - 自動更新では購読情報を取得し直し、各所有者の最新のドキュメントだけを取得する。続きの取得位置は変えない（新しく購読した所有者は続きを取得できるようにする）。
    - 新しいドキュメントがなくても続きのページは取得しない。
- カラム
  - `FeedComponentType::StandardDocuments`（11）を追加し、カラムの追加ダイアログの「Standard.site」グループから追加できる。
  - 一覧の表示は `StandardDocumentListView` を再利用し、ドキュメントを選ぶと全文表示ダイアログを開く。
  - カラムの設定では自動更新の有無と間隔を変更できる（画像のレイアウトは対象外）。

### プランBの実装（作業分割6-2）

Jetstreamで購読先のドキュメントの作成・更新・削除を受信し、カラムの一覧にリアルタイムで反映する。

- 更新方法
  - カラムの更新方法は「なし」「自動更新（定期的な取得、6-1）」「リアルタイム更新（Jetstream）」から1つを選ぶ（排他）。
    - 定期的な取得とリアルタイムの受信が同時に一覧を書き換えると、古い取得結果で新しい変更を戻さないための対策や、受信対象が変わるたびに受信位置を調整する処理が必要になり複雑になるため。
    - 設定値は既存の `auto_loading` と `realtime` をそのまま使い、両方が有効なときはリアルタイム更新を優先する。
  - それぞれ取りこぼす条件があり、許容する。
    - 自動更新: 削除されたドキュメントは一覧から除かれない。1回の更新で所有者ごとに最新の10件までしか取得しない。
    - リアルタイム更新: 購読の追加・解除は、カラムを再読み込みするまで反映しない。最初の取得でPDSを解決できなかった所有者は再読み込みするまで取得し直さない（新しいドキュメントは受信できるが画像は表示しない）。続きの読み込みの取得中に受信した変更は、取得結果で戻ることがある（取得範囲が古いドキュメントのため、まれ）。
- 接続
  - 既存の `FirehoseReceiver` は拡張せず、カラムごとに専用の接続を持つ。
    - `FirehoseReceiver` は全体で1本の接続を共有するシングルトンで、購読するコレクションもポスト用に固定されているため。
    - `ComAtprotoSyncSubscribeReposEx`（JetStreamモード）をそのまま使う。
  - 接続先はリアルタイムフィードと同じ設定（`realtimeServiceEndpoint`、`FirehoseReceiver` の接続先）を使い、`network.bsky.jetstream.subscribeEvents` に以下の条件で接続する。
    - `collections=site.standard.document`
    - `kinds=commit`
    - `dids`（購読中のpublicationの所有者DID）
  - 所有者DIDが多くURLが長くなりすぎる場合（目安200件超）は `dids` を付けずに接続し、受信側で所有者DIDを絞り込む。
    - `site.standard.document` は全体でも流量が少ないため。
  - 受信量が少ないため、別スレッドにはせずメインスレッドで処理する。
  - 接続の確立や受信の失敗はカラムのエラーとしては通知しない（カラムの再読み込みで補えるため）。
  - 切断されたときは間隔をあけて再接続する（5秒から倍々で最大5分）。
    - 間隔は接続できた時点ではなく、pingへの応答かイベントの受信で接続が生きていることを確認できたときに5秒へ戻す。接続できてもすぐに切断される状況で、5秒ごとに接続し直し続けないようにするため。
  - 購読先のドキュメントは流量が少なく、受信がないこと自体は異常ではないため、定期的にpingを送り、応答がなければ接続し直す。
- 受信位置
  - 受信位置は時刻（unix時間のマイクロ秒）だけで管理する。
    - 時刻は保持期間より古くても拒否されず、保持期間の先頭から受信できる（`seq` は古いと `CursorTooOld` で拒否される）。
    - 接続先を変更しても、そのまま使える。
  - 一覧を取得し終えたら、取得を開始した時刻から受信を始める。取得中の変更は取得結果を反映したあとに受信し直すため、受信した内容が優先される。
  - 受信したイベントの `time`（Jetstreamが受け取った時刻。時刻の受信位置と同じ基準）で受信位置を進め、再接続ではそこから受信し直す。
    - 同じイベントを再度受信するが、uriで置き換えるため問題ない。
  - 接続し直すために切断している途中で前の接続から届いたイベントは使わない。受信位置を巻き戻して接続し直すときに、受信位置が先へ進んで巻き戻した範囲の変更を取りこぼさないようにするため。
  - 受信位置を指定せずに接続したときは、接続した時刻から少し（5分）戻した時刻を受信位置とする。受信がないまま切断されても、再接続でその間の変更を受信できるようにするため。少し戻すのはPCとJetstreamの時計のずれを吸収するため。
  - `ConsumerTooSlow` で切断されたときは、同じ受信位置では繰り返すだけになるため、受信位置を捨てて接続した時点から受信する。
  - DNSやTCP、TLSの失敗では受信位置を残し、再接続で続きから受信する。
- `DocumentStreamSource`（`lib/standardsite/`、新規）
  - 一覧を取得する `AbstractDocumentSource` とは異なり受信データが届く形のため、別のクラスとする。
  - `start()` で所有者DIDごとの購読中のpublicationとPDS、受信を始める時刻を受け取る。受信中に呼んだときは、受信対象と受信位置を置き換えて接続し直す。
  - 作成・更新イベントは `StandardDocumentItem` に変換し、次をすべて満たすものだけを通知する（`documentReceived`）。
    - `site` が購読中のpublicationと一致する。
    - uriが所有者DIDの `site.standard.document` を指している（`isDocumentUriOf`）。
  - 更新で `site` が購読外のpublicationに変わったドキュメントは削除として扱う。
  - 削除イベントはuriを通知する（`documentRemoved`）。
- `SubscriptionDocumentSource`
  - 購読情報から取得し直し終えるたびに通知する（`ownersUpdated`）。所有者DIDごとの購読中のpublicationとPDSは `streamTargets()`、取得を開始した時刻は `fetchStartedUs()` で取得する。
    - PDSは受信したドキュメントの画像の取得に使うため、所有者のドキュメントを取得し終えてから通知する。
- `SubscriptionDocumentListModel`
  - `realtime` プロパティを追加し、上記のSourceをつなぐ。
    - リアルタイム更新中は定期的な取得をしない。
    - 一覧を取得し直して `ownersUpdated` を受けたら、その受信対象で取得を開始した時刻から受信を開始し直す。
    - 受信したドキュメントは既存の追加処理に流す（並び順どおりの挿入、公開前のドキュメントの除外、publicationの解決を共用する）。
    - 削除は一覧から除く（基底クラスに `removeItem(uri)` を切り出す）。
  - PDSを解決できていない所有者のドキュメントの画像は表示しない（自分のPDSへ問い合わせない）。
- UI
  - Standard.siteのカラムの設定では、自動更新のチェックボックスの代わりに「更新方法」（なし／自動更新／リアルタイム更新）を選ぶ。間隔は自動更新のときだけ変更できる。
  - 外部のJetstreamに常時接続するため、リアルタイム更新は既定では無効とする。
  - カラムのヘッダーの自動更新のアイコンは、自動更新のときはアクセントカラー、リアルタイム更新のときはリアルタイムフィードと同じくJetstreamに接続中は緑、切断中は灰色にする（`SubscriptionDocumentListModel::receiving`）。
  - 文言は `update_translations` で更新する。
- テスト（`tests/standardsite_test/`）
  - ネットワークには接続せず、`QT_DEBUG` 時のみの入口から受信データや接続状態を直接投入して確認する。
  - 購読中のpublicationの作成イベントで一覧に追加される。購読外のpublicationや他の所有者のuriのレコードは無視される。
  - 更新イベントで置き換わって並び直される。公開日時が未来に変わったドキュメントは一覧から除かれる。
  - 削除イベントで一覧から除かれる。
  - 接続URLの組み立て（`dids` の列挙、`cursor`、所有者DIDが多い場合に `dids` を付けないこと）。
  - 受信位置（受信したイベントの時刻で進めること、通常の切断では残すこと、`ConsumerTooSlow` で捨てること）。
  - 更新方法の排他（リアルタイム更新中は定期的な取得をしない、一覧を取得し直したら受信し直す）。
