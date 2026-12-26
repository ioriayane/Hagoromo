import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.timelinelistmodel 1.0
import tech.relog.hagoromo.notificationlistmodel 1.0
import tech.relog.hagoromo.columnlistmodel 1.0
import tech.relog.hagoromo.searchpostlistmodel 1.0
import tech.relog.hagoromo.searchprofilelistmodel 1.0
import tech.relog.hagoromo.customfeedlistmodel 1.0
import tech.relog.hagoromo.authorfeedlistmodel 1.0
import tech.relog.hagoromo.anyprofilelistmodel 1.0
import tech.relog.hagoromo.knownfollowerslistmodel 1.0
import tech.relog.hagoromo.listfeedlistmodel 1.0
import tech.relog.hagoromo.postthreadlistmodel 1.0
import tech.relog.hagoromo.postversionlistmodel 1.0
import tech.relog.hagoromo.quotedpostlistmodel 1.0
import tech.relog.hagoromo.bookmarkpostlistmodel 1.0
import tech.relog.hagoromo.chatlistmodel 1.0
import tech.relog.hagoromo.chatmessagelistmodel 1.0
import tech.relog.hagoromo.realtime.realtimefeedlistmodel 1.0
import tech.relog.hagoromo.standardsite.subscriptiondocumentlistmodel 1.0
import tech.relog.hagoromo.systemtool 1.0
import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../data"
import "../parts"
import "../compat"

ColumnLayout {
    id: columnView
    spacing: 0

    property string columnKey: ""
    property int componentType: 0
    // Standard.siteのカラムでJetstreamに接続できているか(ヘッダーのアイコンの表示用)
    property bool standardDocumentReceiving: false
    property bool selected: false
    readonly property string headerTitle: componentTypeLabel.text

    property alias settings: settings
    property alias account: account
    property string hoveredLink: ""

    signal requestReply(string account_uuid,
                        string cid, string uri,
                        string reply_root_cid, string reply_root_uri,
                        string avatar, string display_name, string handle, string indexed_at, string text)
    signal requestQuote(string account_uuid,
                        string cid, string uri,
                        string avatar, string display_name, string handle, string indexed_at, string text)
    signal requestMention(string account_uuid, string handle)
    signal requestMessage(string account_uuid, string did, string current_column_key)
    signal requestViewAuthorFeed(string account_uuid, string did, string handle)
    signal requestViewImages(int index, var paths, var alts)
    signal requestViewFeedGenerator(string account_uuid, string name, string uri)
    signal requestViewSearchPosts(string account_uuid, string text, string current_column_key)
    signal requestViewListFeed(string account_uuid, string uri, string name)
    signal requestReportPost(string account_uuid, string uri, string cid)
    signal requestReportAccount(string account_uuid, string did)
    signal requestReportMessage(string account_uuid, string did, string convo_id, string message_id)
    signal requestAddRemoveFromLists(string account_uuid, string did)
    signal requestAddMutedWord(string account_uuid, string text)
    signal requestEditProfile(string account_uuid, string did, string avatar, string banner, string display_name, string description, string pronouns, string website, var links, var callback)
    signal requestEditList(string account_uuid, string uri, string avatar, string name, string description)
    signal requestUpdateThreadGate(string account_uuid, string uri, string threadgate_uri, string type, var rules, var callback)
    signal requestEditPost(string account_uuid, var source, var callback)
    signal requestSubscribeToPosts(string account_uuid, string did, bool post, bool reply)
    // link_url: リンクカードから開くときのリンク先(ドキュメントのURLとの照合用)
    signal requestViewDocument(string account_uuid, string uri, string link_url, string current_column_key)

    signal requestMoveToLeft(string key)
    signal requestMoveToRight(string key)
    signal requestDragStarted(string key)
    signal requestDragMoved(string key, point scene_pos)
    signal requestDragFinished(string key, point scene_pos, bool canceled)
    // ポップアップの上で押している間はカラムの表示領域のスクロールを止める
    signal requestSuppressScroll(bool suppress)
    signal requestRemove(string key)
    signal requestDisplayOfColumnSetting(string key)

    signal errorOccurred(string account_uuid, string code, string message)

    Shortcut {
        enabled: columnView.selected
        context: Qt.ApplicationShortcut
        sequence: StandardKey.MoveToPreviousPage
        onActivated: console.log("PageUp:" + columnView.columnKey)
    }
    Shortcut {
        enabled: columnView.selected
        context: Qt.ApplicationShortcut
        sequence: StandardKey.MoveToNextPage
        onActivated: console.log("PageDown:" + columnView.columnKey)
    }

    ColumnSettings {
        id: settings
        onColumnNameChanged: {
            // リアルタイムフィードはルールの名前が変わると見出しも変わる
            if(componentType === 9){
                componentTypeLabel.addText = " : " + settings.columnName
            }
        }
    }
    Account {
        id: account
    }
    SystemTool {
        id: systemTool
    }

    Component {
        id: timelineComponent
        TimelineView {
            model: TimelineListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                displayInterval: settings.displayInterval
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                visibleReplyToUnfollowedUsers: settings.visibleReplyToUnfollowedUsers
                visibleRepostOfOwn: settings.visibleRepostOfOwn
                visibleRepostOfFollowingUsers: settings.visibleRepostOfFollowingUsers
                visibleRepostOfUnfollowingUsers: settings.visibleRepostOfUnfollowingUsers
                visibleRepostOfMine: settings.visibleRepostOfMine
                visibleRepostByMe: settings.visibleRepostByMe
                visibleContainingMutedWord: false   // ミュートワードを含むときは完全非表示

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(columnView.account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(columnView.account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)

            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }
    Component {
        id: listNotificationComponent
        NotificationListView {
            model: NotificationListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                displayInterval: settings.displayInterval
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                visibleLike: settings.visibleLike
                visibleRepost: settings.visibleRepost
                visibleFollow: settings.visibleFollow
                visibleMention: settings.visibleMention
                visibleReply: settings.visibleReply
                visibleQuote: settings.visibleQuote
                visibleLikeViaRepost: settings.visibleLikeViaRepost
                visibleRepostViaRepost: settings.visibleRepostViaRepost
                visibleSubscribedPost: settings.visibleSubscribedPost
                visibleContainingMutedWord: true   // 通知はミュートワードを含んでらたたんで表示
                updateSeenNotification: settings.updateSeenNotification
                aggregateReactions: settings.aggregateReactions

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)
            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })
            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }
    Component {
        id: postThreadComponent
        PostThreadView {
            id: postThreadView
            model: PostThreadListModel {
                autoLoading: false
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                postThreadUri: postThreadView.postUri

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType
            subTitle: qsTr("Post thread")

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })
            onRequestViewPostVersions: (uri) => columnStackView.push(postVersionsComponent, { "postUri": uri })
            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
            onBack: {
                if(!columnStackView.empty){
                    columnStackView.pop()
                }
            }
        }
    }
    Component {
        id: quotedPostsComponent
        PostThreadView {
            id: quotedPostsView
            model: QuotedPostListModel {
                autoLoading: false
                displayInterval: 0
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                postUri: quotedPostsView.postUri

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType
            subTitle: qsTr("Quotes")
            useNext: true

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
            onBack: {
                if(!columnStackView.empty){
                    columnStackView.pop()
                }
            }
        }
    }

    Component {
        id: postVersionsComponent
        PostThreadView {
            id: postVersionsView
            model: PostVersionListModel {
                autoLoading: false
                displayInterval: 0
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                postUri: postVersionsView.postUri

                onErrorOccurred: (code, message) => {
                                     if(code === "ScopeMissingError"){
                                         // 編集履歴の権限を追加する前にログインしたアカウント
                                         message = qsTr("Viewing the edit history requires an additional permission. Please log in to this account again.")
                                     }
                                     columnView.errorOccurred(columnView.account.uuid, code, message)
                                 }
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType
            subTitle: qsTr("Edit history")
            versionMode: true

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
            onBack: {
                if(!columnStackView.empty){
                    columnStackView.pop()
                }
            }
        }
    }

    Component {
        id: profileComponent
        ProfileView {
            imageLayoutType: settings.imageLayoutType
            autoHideDetailMode: settings.autoHideDetailMode
            enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)
            onRequestMention: (handle) =>
                              columnView.requestMention(account.uuid, handle)
            onRequestMessage: (did) => columnView.requestMessage(account.uuid, did, columnView.columnKey)
            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })
            onRequestViewAuthorFeed: (did, handle) =>
                                     columnView.requestViewAuthorFeed(account.uuid, did, handle)

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewKnownFollowers: (did) => columnStackView.push(knownFollowersComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestViewListDetail: (uri) => columnStackView.push(listDetailComponent, { "listUri": uri })
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestReportAccount: (did) => columnView.requestReportAccount(account.uuid, did)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)
            onRequestAddRemoveFromLists: (did) => columnView.requestAddRemoveFromLists(account.uuid, did)
            onRequestEditProfile: (did, avatar, banner, display_name, description, pronouns, website, links, callback) => {
                                      columnView.requestEditProfile(account.uuid, did, avatar, banner, display_name, description, pronouns, website, links, callback)
                                  }
            onRequestSubscribeToPosts: (did, post, reply) => columnView.requestSubscribeToPosts(account.uuid, did, post, reply)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink

            onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            onBack: {
                if(!columnStackView.empty){
                    columnStackView.pop()
                }
            }
        }
    }
    Component {
        id: searchPostsComponent
        TimelineView {
            model: SearchPostListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                displayInterval: settings.displayInterval
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                text: settings.columnValue

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }
    Component {
        id: searchProfilesComponent
        ProfileListView {
            accountDid: account.did
            unfollowAndRemove: false
            model: SearchProfileListModel {
                autoLoading: settings.autoLoading
                text: settings.columnValue

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }
    Component {
        id: customComponent
        TimelineView {
            model: CustomFeedListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                displayInterval: settings.displayInterval
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                uri: settings.columnValue
                visibleContainingMutedWord: false   // ミュートワードを含むときは完全非表示
                onSavingChanged: {
                    saveFeedMenuItem.saving = saving
                }
                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }

    Component {
        id: authorFeedComponent
        TimelineView {
            model: AuthorFeedListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                displayInterval: 0
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                authorDid: settings.columnValue

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }
    Component {
        id: likesProfilesComponent
        AnyProfileListView {
            accountDid: account.did
            autoLoading: settings.autoLoading
            type: AnyProfileListModel.Like

            onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
            onBack: {
                if(!columnStackView.empty){
                    columnStackView.pop()
                }
            }
        }
    }
    Component {
        id: repostsProfilesComponent
        AnyProfileListView {
            accountDid: account.did
            autoLoading: settings.autoLoading
            type: AnyProfileListModel.Repost

            onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
            onBack: {
                if(!columnStackView.empty){
                    columnStackView.pop()
                }
            }
        }
    }
    Component {
        id: knownFollowersComponent
        ProfileListView {
            id: profileListView
            accountDid: account.did
            unfollowAndRemove: false
            model: KnownFollowersListModel {
                autoLoading: false
                targetDid: profileListView.userDid

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }
    Component {
        id: listDetailComponent
        ListDetailView {
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestEditList: (uri, avatar, name, description) => columnView.requestEditList(account.uuid, uri, avatar, name, description)

            onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink

            onBack: {
                if(!columnStackView.empty){
                    columnStackView.pop()
                }
            }
        }
    }
    Component {
        id: listFeedComponent
        TimelineView {
            model: ListFeedListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                uri: settings.columnValue
                visibleContainingMutedWord: false   // ミュートワードを含むときは完全非表示

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(columnView.account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(columnView.account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)

            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }

    Component {
        id: chatListComponent
        ChatListView {
            onRequestViewChatMessage: (convo_id, dids) => {
                                          console.log("onRequestViewChatMessage:" + convo_id + ", " + dids)
                                          settings.columnValue = convo_id
                                          settings.columnValueList = dids
                                          columnStackView.push(chatMessageListComponent)
                                      }
            onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
        }
    }
    Component {
        id: chatMessageListComponent
        ChatMessageListView {
            id: chatMesssageListView
            accountDid: account.did
            listView.model: ChatMessageListModel {
                convoId: settings.columnValue
                memberDids: settings.columnValueList
                autoLoading: true
                loadingInterval: 2000
                onErrorOccurred: (code, message) => {
                                    if(code === "InvalidToken" && message === "Bad token scope"){
                                        chatMesssageListView.errorMessageOnChatMessageList.visible = true
                                    }else{
                                        columnView.errorOccurred(columnView.account.uuid, code, message)
                                    }
                                }
                onFinishSent: (success) => chatMesssageListView.finishSent(success)
            }

            onRequestReportMessage: (did, convo_id, message_id) => columnView.requestReportMessage(account.uuid, did, convo_id, message_id)
            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }

    Component {
        id: realtimeFeedComponent
        TimelineView {
            model: RealtimeFeedListModel {
                enableNotificationsForReactionsOnReposts: settings.enableNotificationsForReactionsOnReposts
                selectorJson: settings.columnValue
                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
                onReceivingChanged: {
                    autoIconImage.iconColor = Material.color(Material.Green)
                    autoIconImage.enabled = receiving
                }
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(columnView.account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(columnView.account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)

            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewListFeed: (uri, name) => columnView.requestViewListFeed(account.uuid, uri, name)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }

    Component {
        id: bookmarkPostComponent
        TimelineView {
            model: BookmarkPostListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                visibleContainingMutedWord: false   // ミュートワードを含むときは完全非表示

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            accountDid: account.did
            imageLayoutType: settings.imageLayoutType

            onRequestReply: (cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestReply(columnView.account.uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text)
            onRequestQuote: (cid, uri, avatar, display_name, handle, indexed_at, text) =>
                            columnView.requestQuote(columnView.account.uuid, cid, uri, avatar, display_name, handle, indexed_at, text)

            onRequestViewThread: (uri) => {
                                     // スレッドを表示する基準PostのURIはpush()の引数のJSONで設定する
                                     // これはPostThreadViewのプロパティにダイレクトに設定する
                                     columnStackView.push(postThreadComponent, { "postUri": uri })
                                 }
            onRequestViewQuotes: (uri) => columnStackView.push(quotedPostsComponent, { "postUri": uri })

            onRequestViewImages: (index, paths, alts) => columnView.requestViewImages(index, paths, alts)
            onRequestViewDocument: (uri, link_url) => columnView.requestViewDocument(account.uuid, uri, link_url, columnView.columnKey)

            onRequestViewProfile: (did) => columnStackView.push(profileComponent, { "userDid": did })
            onRequestViewFeedGenerator: (name, uri) => columnView.requestViewFeedGenerator(account.uuid, name, uri)
            onRequestViewLikedBy: (uri) => columnStackView.push(likesProfilesComponent, { "targetUri": uri })
            onRequestViewRepostedBy: (uri) => columnStackView.push(repostsProfilesComponent, { "targetUri": uri })
            onRequestViewSearchPosts: (text) => columnView.requestViewSearchPosts(account.uuid, text, columnView.columnKey)
            onRequestReportPost: (uri, cid) => columnView.requestReportPost(account.uuid, uri, cid)
            onRequestAddMutedWord: (text) => columnView.requestAddMutedWord(account.uuid, text)
            onRequestUpdateThreadGate: (uri, threadgate_uri, type, rules, callback) => columnView.requestUpdateThreadGate(account.uuid, uri, threadgate_uri, type, rules, callback)
            onRequestEditPost: (source, callback) => columnView.requestEditPost(account.uuid, source, callback)

            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }

    Component {
        id: standardDocumentsComponent
        StandardDocumentListView {
            model: SubscriptionDocumentListModel {
                autoLoading: settings.autoLoading
                loadingInterval: settings.loadingInterval
                realtime: settings.realtime
                onReceivingChanged: columnView.standardDocumentReceiving = receiving

                onErrorOccurred: (code, message) => columnView.errorOccurred(columnView.account.uuid, code, message)
            }
            onRequestViewDocument: (uri) => columnView.requestViewDocument(account.uuid, uri, "", columnView.columnKey)
            onHoveredLinkChanged: columnView.hoveredLink = hoveredLink
        }
    }

    // カラムの外(全文表示ダイアログなど)からスレッドを開く
    function openThread(uri){
        columnStackView.push(postThreadComponent, { "postUri": uri })
    }

    function load(){
        console.log("ColumnLayout:componentType=" + componentType)
        if(componentType === 0){
            columnStackView.push(timelineComponent)
            componentTypeLabel.addText = ""
        }else if(componentType === 1){
            columnStackView.push(listNotificationComponent)
            componentTypeLabel.addText = ""
        }else if(componentType === 2){
            columnStackView.push(searchPostsComponent)
            componentTypeLabel.addText = " : " + settings.columnValue
        }else if(componentType === 3){
            columnStackView.push(searchProfilesComponent)
            componentTypeLabel.addText = " : " + settings.columnValue
        }else if(componentType === 4){
            columnStackView.push(customComponent)
            componentTypeLabel.addText = " : " + settings.columnName
        }else if(componentType === 5){
            columnStackView.push(authorFeedComponent)
            componentTypeLabel.addText = " : " + settings.columnName
        }else if(componentType === 6){
            columnStackView.push(listFeedComponent)
            componentTypeLabel.addText = " : " + settings.columnName
        }else if(componentType === 7){
            columnStackView.push(chatListComponent)
            componentTypeLabel.addText = ""
        }else if(componentType === 8){
            columnStackView.push(chatMessageListComponent)
            componentTypeLabel.addText = ""
        }else if(componentType === 9){
            columnStackView.push(realtimeFeedComponent)
            componentTypeLabel.addText = " : " + settings.columnName
        }else if(componentType === 10){
            columnStackView.push(bookmarkPostComponent)
            //componentTypeLabel.addText = " : " + settings.columnName
        }else if(componentType === 11){
            columnStackView.push(standardDocumentsComponent)
            componentTypeLabel.addText = ""
        }else{
            columnStackView.push(timelineComponent)
            componentTypeLabel.addText = ""
        }
    }

    ClickableFrame {
        id: profileFrame
        Layout.fillWidth: true
        Layout.topMargin: 1
        contentWidth: headerLayout.implicitWidth
        contentHeight: headerLayout.implicitHeight
        leftPadding: 0
        topPadding: 0
        rightPadding: 10
        bottomPadding: 0

        borderColor: columnView.selected ? Material.color(Material.BlueGrey) : Material.color(Material.Grey, Material.Shade600)

        onClicked: (mouse) => {
                       if(columnStackView.currentItem.listView){
                           columnStackView.currentItem.listView.positionViewAtBeginning()
                       }
                   }

        DragHandler {
            // ヘッダーのドラッグでカラムの並べ替え
            // アイテム自体は動かさず、位置の通知だけ行う（表示や入れ替えはmain.qml側）
            id: headerDragHandler
            target: null
            acceptedButtons: Qt.LeftButton
            grabPermissions: PointerHandler.CanTakeOverFromAnything
            cursorShape: Qt.ClosedHandCursor
            property point lastScenePos: Qt.point(0, 0)
            property bool dragCanceled: false
            onActiveChanged: {
                if(active){
                    // ここで同期的にFlickableを止めないとドラッグを奪われる
                    lastScenePos = centroid.scenePosition
                    columnView.requestDragStarted(columnView.columnKey)
                    columnView.requestDragMoved(columnView.columnKey, lastScenePos)
                }else{
                    // グラブを奪われたときはactiveがfalseになった後にcanceledが来るので
                    // 判定できるように通知を遅らせる
                    dragCanceled = false
                    Qt.callLater(headerDragHandler.notifyDragFinished)
                }
            }
            onCanceled: dragCanceled = true
            property bool pressedOnPopup: false
            onGrabChanged: (transition, point) => {
                // ダイアログなどのポップアップの上で押したときはカラムのドラッグにしない
                // ポップアップの下にあるヘッダーにも押下が届くため、そのままだとポップアップの
                // ドラッグやボタンの操作を奪ってしまう。離すまでドラッグを開始しないようにする
                // (ヘッダーに届いた操作はカラムの表示領域のスクロールにも渡るので、それも止める)
                if(transition === PointerDevice.GrabPassive){
                    if(isOnPopup(point.scenePosition)){
                        pressedOnPopup = true
                        dragThreshold = 32767   // 設定できる最大値
                        columnView.requestSuppressScroll(true)
                    }
                }else if(transition === PointerDevice.UngrabPassive
                         || transition === PointerDevice.CancelGrabPassive){
                    if(pressedOnPopup){
                        pressedOnPopup = false
                        dragThreshold = undefined
                        columnView.requestSuppressScroll(false)
                    }
                }
            }
            function isOnPopup(scene_pos) {
                var overlay = columnView.Overlay.overlay
                if(!overlay){
                    return false
                }
                var p = overlay.mapFromItem(null, scene_pos.x, scene_pos.y)
                return overlay.childAt(p.x, p.y) !== null
            }
            onCentroidChanged: {
                if(active){
                    lastScenePos = centroid.scenePosition
                    columnView.requestDragMoved(columnView.columnKey, lastScenePos)
                }
            }
            function notifyDragFinished() {
                columnView.requestDragFinished(columnView.columnKey, lastScenePos, dragCanceled)
            }
        }

        RowLayout {
            id: headerLayout
            anchors.fill: parent
            spacing: 0
            IconButton {
                id: leftIconButton
                Layout.preferredWidth: AdjustedValues.b30
                Layout.preferredHeight: AdjustedValues.b30
                visible: columnStackView.depth > 1
                flat: true
                iconSource: "../images/arrow_left_double.png"
                toolTipText: qsTr("Back to first")
                onClicked: columnStackView.pop(null)
            }

            AvatarImage {
                id: avatarImage
                Layout.leftMargin: 10
                Layout.preferredWidth: AdjustedValues.i24
                Layout.preferredHeight: AdjustedValues.i24
                source: account.avatar
                onClicked: columnStackView.push(profileComponent, { "userDid": account.did })
            }

            ColumnLayout {
                spacing: 0
                Layout.leftMargin: 5
                Layout.topMargin: 5
                Layout.bottomMargin: 5
                Layout.preferredWidth: accountInfoLabel.contentWidth
                Layout.maximumWidth: columnView.width - profileFrame.rightPadding -
                                     leftIconButton.Layout.preferredWidth -
                                     avatarImage.Layout.preferredWidth - avatarImage.Layout.leftMargin -
                                     autoIconImage.Layout.preferredWidth - autoIconImage.Layout.rightMargin -
                                     settingButton.Layout.preferredWidth - 5
                Label {
                    id: componentTypeLabel
                    elide: Text.ElideRight
                    font.pointSize: AdjustedValues.f10
                    text: baseText[componentType] + addText
                    property var baseText: [
                        qsTr("Home"),
                        qsTr("Notifications"),
                        qsTr("Search posts"),
                        qsTr("Search users"),
                        qsTr("Feed"),
                        qsTr("User"),
                        qsTr("List"),
                        qsTr("Chat"),
                        qsTr("Chat"),
                        qsTr("Realtime"),
                        qsTr("Saved posts"),
                        qsTr("Subscribed articles"),
                        qsTr("Unknown")
                    ]
                    property string addText: ""
                }
                Label {
                    id: accountInfoLabel
                    text: "@" + account.handle + " - " + account.service
                    font.pointSize: AdjustedValues.f8
                    elide: Text.ElideRight
                    color: Material.color(Material.Grey)
                }
            }
            Item {
                Layout.fillWidth: true
                height: 1
            }
            Image {
                id: autoIconImage
                Layout.preferredWidth: AdjustedValues.i16
                Layout.preferredHeight: AdjustedValues.i16
                Layout.rightMargin: 3
                Layout.alignment: Qt.AlignVCenter
                // Standard.siteは自動更新とリアルタイム更新の排他(リアルタイム更新を優先)
                // リアルタイム更新のときはリアルタイムフィードと同じく、接続中は緑、切断中は灰色にする
                // (リアルタイムフィードは受信状態に合わせてenabledとiconColorを直接変更する)
                enabled: columnView.componentType === 11
                         ? (settings.realtime ? columnView.standardDocumentReceiving : settings.autoLoading)
                         : settings.autoLoading
                source: "../images/auto.png"
                layer.enabled: true
                layer.effect: ColorOverlayC {
                    color: autoIconImage.enabled ? autoIconImage.iconColor : Material.color(Material.Grey)
                }
                property color iconColor: (columnView.componentType === 11 && settings.realtime)
                                          ? Material.color(Material.Green) : Material.accentColor
            }
            IconButton {
                id: settingButton
                Layout.preferredWidth: AdjustedValues.b30
                Layout.preferredHeight: AdjustedValues.b24
                iconSource: "../images/settings.png"
                toolTipText: qsTr("Column settings")
                iconSize: AdjustedValues.i16
                onClicked: popup.open()
                MenuEx {
                    id: popup
                    Action {
                        icon.source: "../images/arrow_back.png"
                        text: qsTr("Move to left")
                        onTriggered: requestMoveToLeft(columnKey)
                    }
                    Action {
                        icon.source: "../images/arrow_forward.png"
                        text: qsTr("Move to right")
                        onTriggered: requestMoveToRight(columnKey)
                    }
                    Action {
                        icon.source: "../images/delete.png"
                        text: qsTr("Delete column")
                        onTriggered: requestRemove(columnKey)
                    }
                    MenuSeparator {}
                    MenuEx {
                        id: feedMenu
                        title: qsTr("Feed")
                        enabled: (componentType === 4) && columnStackView.depth === 1
                        font.pointSize: AdjustedValues.f8
                        Action {
                            text: qsTr("Copy url")
                            icon.source: "../images/copy.png"
                            onTriggered: {
                                if(componentType === 4){
                                    systemTool.copyToClipboard(columnStackView.get(0).model.getOfficialUrl())
                                }
                            }
                        }
                        Action {
                            text: qsTr("Open in Official")
                            icon.source: "../images/open_in_other.png"
                            onTriggered: {
                                if(componentType === 4){
                                    Qt.openUrlExternally(columnStackView.get(0).model.getOfficialUrl())
                                }
                            }
                        }
                        Action {
                            id: saveFeedMenuItem
                            icon.source: "../images/bookmark_add.png"
                            text: saving ? qsTr("Drop") : qsTr("Save")
                            property bool saving: false
                            onTriggered: {
                                if(componentType === 4){
                                    if(saving){
                                        console.log("drop bookmark")
                                        columnStackView.get(0).model.removeGenerator()
                                    }else{
                                        console.log("save bookmark")
                                        columnStackView.get(0).model.saveGenerator()
                                    }
                                }
                            }
                        }
                    }
                    MenuSeparator {}
                    Action {
                        icon.source: "../images/settings.png"
                        text: qsTr("Settings")
                        onTriggered: requestDisplayOfColumnSetting(columnKey)
                    }
                }
            }
        }
    }

    StackView {
        id: columnStackView
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        onCurrentItemChanged: {
            if(currentItem.model === undefined){
                return
            }
            if(currentItem.model.rowCount() > 0){
                if(currentItem.resume){
                    currentItem.resume()
                }
                return
            }
            currentItem.model.setAccount(account.uuid)
            currentItem.model.getLatest()
        }
    }
}
