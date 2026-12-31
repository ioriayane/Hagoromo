pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import Qt.labs.platform as P

import tech.relog.hagoromo.recordoperator 1.0
import tech.relog.hagoromo.scheduledpostoperator 1.0
import tech.relog.hagoromo.mochottlinkoperator 1.0
import tech.relog.hagoromo.draftoperator 1.0
import tech.relog.hagoromo.draftlistmodel 1.0
import tech.relog.hagoromo.accountlistmodel 1.0
import tech.relog.hagoromo.controls.languagelistmodel 1.0
import tech.relog.hagoromo.externallink 1.0
import tech.relog.hagoromo.feedgeneratorlink 1.0
import tech.relog.hagoromo.controls.embedimagelistmodel 1.0
import tech.relog.hagoromo.listlink 1.0
import tech.relog.hagoromo.postlink 1.0
import tech.relog.hagoromo.systemtool 1.0
import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../compat"
import "../parts"

Item {
    id: postDialogItem

    property int dialog_no: -1
    property int dialog_default_x: -1
    property int dialog_default_y: -1
    property alias dialog_x: postDialogPosition.x   // xは位置決め用Item
    property alias dialog_y: postDialogPosition.y   // yは位置決め用Item
    property real basisHeight: parentHeight * 0.9 - postDialog.topPadding - postDialog.bottomPadding
    property int parentWidth: 800
    property int parentHeight: 600

    property alias accountModel: accountCombo.model

    property string defaultAccountUuid: ""
    property string postType: "normal"  // normal, reply, quote

    property string replyCid: ""
    property string replyUri: ""
    property string replyRootCid: ""
    property string replyRootUri: ""
    property string replyAvatar: ""
    property string replyDisplayName: ""
    property string replyHandle: ""
    property string replyIndexedAt: ""
    property string replyText: ""

    property bool quoteValid: (quoteUri.startsWith("at://") && quoteCid.length > 0)
    property string quoteCid: ""
    property string quoteUri: ""
    property string quoteAvatar: ""
    property string quoteDisplayName: ""
    property string quoteHandle: ""
    property string quoteIndexedAt: ""
    property string quoteText: ""

    property alias postText: postText
    property alias recordOperator: createRecord

    // 300文字を超えるときはmochottの長文投稿にする
    property bool longPostMode: postText.realTextLength > (300 - embedImageListModel.adjustPostLength)
    property bool longPostAvailable: addPollDialog.appliedOptions.length === 0 &&
                                     embedImageListModel.count <= 10 &&
                                     postText.byteLength <= 100000
    // ブラウザでmochottとの連携をしてもらっている
    property bool mochottWaiting: false
    // Chronoskyのスケジューラを認可するページをブラウザで開いた
    property bool schedulerAuthorizationWaiting: false
    // Chronoskyで予約する日時(Date)。nullのときは通常の投稿
    property var scheduledAt: null
    property bool scheduleMode: scheduledAt !== null

    // 入力欄のサイズ（AdjustedValues.ratio適用前の値。SettingsCで保存）
    readonly property real editorMinimumWidth: 520
    readonly property real editorMinimumHeight: 150
    property real editorWidth: editorMinimumWidth
    property real editorHeight: editorMinimumHeight

    SettingsC {
        category: "PostDialog"
        property alias editorWidth: postDialogItem.editorWidth
        property alias editorHeight: postDialogItem.editorHeight
    }

    signal errorOccurred(string account_uuid, string code, string message)
    signal scheduled(string account_uuid, var scheduled_at, string warning, string authorization_url)
    signal requestOpenScheduledPostList(string account_uuid)
    signal closed()
    signal closedDialog()
    signal changeActiveDialog(int dialog_no, bool active)
    signal requestNotifyProgress(string itemId, string contentId, string headerText, string message, bool fixedWidth)
    signal requestClearProgress(string itemId, string contentId)
    signal requestClearAllProgress(string itemId)

    // 要求サイズ(ratio適用前)を表示可能な範囲に収めて入力欄に適用し、適用後のサイズ(ratio適用前)を返す
    // from_origin: trueのときはダイアログが左上にある前提で上限を計算する（表示位置の決定前用）
    function fitEditorSize(request_width, request_height, from_origin){
        var ratio = AdjustedValues.ratio
        var others_width = postDialog.width - postTextFrame.width
        var others_height = postDialog.height - postTextFrame.height
        var max_width = postDialogItem.parentWidth - others_width
        var max_height = postDialogItem.basisHeight - (mainLayout.height - postTextFrame.height)
        if(!from_origin){
            max_width -= postDialogPosition.x
            max_height = Math.min(max_height,
                                  postDialogItem.parentHeight - postDialogPosition.y - others_height)
        }
        var w = Math.max(editorMinimumWidth * ratio, Math.min(request_width * ratio, max_width))
        var h = Math.max(editorMinimumHeight * ratio, Math.min(request_height * ratio, max_height))
        postTextFrame.Layout.preferredWidth = w
        postTextFrame.Layout.preferredHeight = h
        return Qt.size(w / ratio, h / ratio)
    }

    function open(){
        // 保存値はウインドウが広い場合に備えて維持し、表示サイズのみ収める
        fitEditorSize(postDialogItem.editorWidth, postDialogItem.editorHeight, true)
        var tmp_x = (postDialogItem.parentWidth - postDialog.width) * 0.5
        var tmp_y = (postDialogItem.parentHeight - scrollView.implicitHeight - postDialog.topPadding - postDialog.bottomPadding) * 0.5
        var offset = AdjustedValues.s15
        if(postDialogItem.dialog_default_x >= 0 &&
                postDialogItem.dialog_default_y >= 0 &&
                (postDialogItem.dialog_default_x + postDialog.width + offset) <= postDialogItem.parentWidth &&
                (postDialogItem.dialog_default_y + postDialog.height + offset) <= postDialogItem.parentHeight){
            tmp_x = postDialogItem.dialog_default_x + offset
            tmp_y = postDialogItem.dialog_default_y + offset
        }
        postDialogPosition.x = tmp_x
        postDialogPosition.y = tmp_y
        postDialog.open()
    }
    // 他のポストダイアログより前面に表示する
    // zを変えるとOverlayにクリックを止められるので、Overlay内の並び順を変える
    // (backgroundの親がPopupの実体のアイテム)
    function bringToFront(){
        systemTool.bringToFront(postDialog.background.parent)
    }
    function close() {
        if (dialog_no >= 0) {
            requestClearAllProgress("postDialog_" + dialog_no)
        }
        visible = false
        closedDialog()
        closed()
    }

    function currentAccountUuid(){
        return postDialogItem.accountModel.item(accountCombo.currentIndex, AccountListModel.UuidRole)
    }

    // 長文投稿の前にmochottとの連携とpublicationを確認する
    // post_after_check: 確認できたらそのまま投稿する(ユーザーが投稿を押したときだけ)
    function checkMochottLink(post_after_check){
        var uuid = currentAccountUuid()
        mochottLink.setAccount(uuid)
        if(!mochottLink.hasRequiredScope()){
            postDialogItem.errorOccurred(uuid, "MochottScopeMissing",
                                         qsTr("Posting a long post requires permission to write to mochott. Please log in to this account again."))
            return
        }
        mochottLink.postAfterCheck = post_after_check
        mochottLink.check()
    }

    // Chronoskyで予約できるアカウントか確認する
    function checkChronoskyAccount(){
        var row = accountCombo.currentIndex
        var uuid = currentAccountUuid()
        if(postDialogItem.accountModel.item(row, AccountListModel.AuthTypeRole) !== "oauth"){
            postDialogItem.errorOccurred(uuid, "ScheduledPostOAuthOnly",
                                         qsTr("Scheduled posts are available only for accounts logged in with OAuth."))
            return false
        }
        if(!postDialogItem.accountModel.item(row, AccountListModel.AllowedChronoskyRole)){
            postDialogItem.errorOccurred(uuid, "ChronoskyScopeMissing",
                                         qsTr("Scheduling a post requires permission to use Chronosky. Please log in to this account again."))
            return false
        }
        return true
    }

    function openSchedulePopup(){
        if(!checkChronoskyAccount()){
            return
        }
        if(postDialogItem.scheduleMode){
            scheduleDateTimePicker.setDateTime(postDialogItem.scheduledAt)
        }else{
            // 5分以上先にする必要があるので10分後以降の5分単位の時刻を初期値にする
            var d = new Date(Date.now() + 10 * 60 * 1000)
            d.setSeconds(0, 0)
            d.setMinutes(d.getMinutes() + (5 - d.getMinutes() % 5) % 5)
            scheduleDateTimePicker.setDateTime(d)
        }
        scheduledPost.setAccount(currentAccountUuid())
        scheduledPost.loadUsage()
        schedulePopup.open()
    }

    function submitScheduledPost(){
        if(!checkChronoskyAccount()){
            return
        }
        postDialog.close()

        var uuid = currentAccountUuid()

        // 下書きを適用していたら消す
        if(selectDraftDialog.appliedDraftId.length > 0){
            draftOperator.setAccount(uuid)
            draftOperator.deleteDraft(selectDraftDialog.appliedDraftId)
        }
        scheduledPost.setAccount(uuid)
        scheduledPost.clear()
        scheduledPost.setScheduledAt(postDialogItem.scheduledAt)
        scheduledPost.setText(postText.text)
        scheduledPost.setPostLanguages(languageSelectionDialog.selectedLanguages)
        if(postDialogItem.postType !== "reply"){
            // replyのときは制限の設定はできない
            scheduledPost.setThreadGate(selectThreadGateDialog.selectedType, selectThreadGateDialog.selectedOptions)
            scheduledPost.setPostGate(selectThreadGateDialog.selectedQuoteEnabled, [])
        }
        if(postDialogItem.postType === "reply"){
            scheduledPost.setReply(postDialogItem.replyCid, postDialogItem.replyUri, postDialogItem.replyRootCid, postDialogItem.replyRootUri)
        }
        if(postDialogItem.quoteValid){
            scheduledPost.setQuote(postDialogItem.quoteCid, postDialogItem.quoteUri)
        }
        if(selfLabelsButton.value.length > 0){
            scheduledPost.setSelfLabels([selfLabelsButton.value])
        }
        if(externalLink.valid){
            // サムネイルはChronoskyが公開時に取得する
            scheduledPost.setExternalLink(externalLink.uri, externalLink.title, externalLink.description, externalLink.thumb)
        }else if(feedGeneratorLink.valid){
            scheduledPost.setFeedGeneratorLink(feedGeneratorLink.uri, feedGeneratorLink.cid)
        }else if(listLink.valid){
            scheduledPost.setFeedGeneratorLink(listLink.uri, listLink.cid)
        }else if(embedImageListModel.count > 0){
            scheduledPost.setImages(embedImageListModel.uris(), embedImageListModel.alts())
        }
        scheduledPost.schedule()
    }

    function submitPost(){
        postDialog.close()

        var row = accountCombo.currentIndex;

        // 下書きを適用していたら消す
        if(selectDraftDialog.appliedDraftId.length > 0){
            draftOperator.setAccount(postDialogItem.accountModel.item(row, AccountListModel.UuidRole))
            draftOperator.deleteDraft(selectDraftDialog.appliedDraftId)
        }
        // 投稿
        createRecord.setAccount(postDialogItem.accountModel.item(row, AccountListModel.UuidRole))
        createRecord.clear()
        createRecord.setText(postText.text)
        createRecord.setPostLanguages(languageSelectionDialog.selectedLanguages)
        if(postDialogItem.longPostMode){
            createRecord.setLongPost(mochottLink.profileUri, mochottLink.standardPublication, qsTr("Show more"))
        }
        if(postDialogItem.postType !== "reply"){
            // replyのときは制限の設定はできない
            createRecord.setThreadGate(selectThreadGateDialog.selectedType, selectThreadGateDialog.selectedOptions)
            createRecord.setPostGate(selectThreadGateDialog.selectedQuoteEnabled, [])
        }
        if(postDialogItem.postType === "reply"){
            createRecord.setReply(postDialogItem.replyCid, postDialogItem.replyUri, postDialogItem.replyRootCid, postDialogItem.replyRootUri)
        }
        if(postDialogItem.quoteValid){
            createRecord.setQuote(postDialogItem.quoteCid, postDialogItem.quoteUri)
        }
        if(selfLabelsButton.value.length > 0){
            createRecord.setSelfLabels([selfLabelsButton.value])
        }
        if(externalLink.valid){
            createRecord.setExternalLink(externalLink.uri, externalLink.title, externalLink.description, externalLink.thumbLocal)
            createRecord.postWithImages()
        }else if(feedGeneratorLink.valid){
            createRecord.setFeedGeneratorLink(feedGeneratorLink.uri, feedGeneratorLink.cid)
            createRecord.post()
        }else if(listLink.valid){
            createRecord.setFeedGeneratorLink(listLink.uri, listLink.cid)
            createRecord.post()
        }else if(embedImageListModel.count > 0){
            createRecord.setImages(embedImageListModel.uris(), embedImageListModel.alts())
            createRecord.postWithImages()
        }else if(addPollDialog.appliedOptions.length > 0){
            createRecord.setPoll(addPollDialog.appliedOptions, addPollDialog.appliedDuration)
            createRecord.postWithPoll()
        }else{
            createRecord.post()
        }
    }

    function openWithFiles(urls){
        if(embedImageListModel.append(urls)){
            postDialogItem.open()
        }else{
            close()
        }
    }



    Item {
        id: postDialogPosition
        width: postDialog.width
        height: postDialog.height
        Dialog {
            id: postDialog
            modal: false
            closePolicy: Popup.NoAutoClose
            topPadding: 20
            bottomPadding: 20
            rightPadding: 0
            focus: true
            onActiveFocusChanged: {
                console.log("Focus of dialog changed(" + postDialogItem.dialog_no + "):" + activeFocus)
                postDialogItem.changeActiveDialog(postDialogItem.dialog_no, activeFocus)
            }

            background: Rectangle {
                border.color: postDialog.activeFocus ? Material.color(Material.Grey, Material.Shade600) : Material.dialogColor
                color: Material.dialogColor
                radius: Material.dialogRoundedScale
                MouseArea {
                    id: dragArea
                    anchors.fill: parent
                    cursorShape: Qt.SizeAllCursor
                    // 下に重なっているカラムのヘッダーなどにドラッグを奪われないようにする
                    preventStealing: true
                    drag.target: postDialogPosition
                    drag.minimumX: 0
                    drag.minimumY: 0
                    drag.maximumX: postDialogItem.parentWidth - postDialogPosition.width
                    drag.maximumY: postDialogItem.parentHeight - postDialogPosition.height
                    onPressed: postText.forceActiveFocus()
                }
            }

            onOpened: {
                var i = postDialogItem.accountModel.indexAt(postDialogItem.defaultAccountUuid)
                accountCombo.currentIndex = -1
                if(i >= 0){
                    accountCombo.currentIndex = i
                } else {
                    accountCombo.currentIndex = postDialogItem.accountModel.getMainAccountIndex()
                }
                if(postText.text.length > 0){
                    postText.cursorPosition = postText.text.length
                }
                postText.forceActiveFocus()
            }
            onClosed: postDialogItem.closedDialog()

            Shortcut {  // Post
                enabled: postDialog.visible && postButton.enabled && postText.focus && postDialog.activeFocus
                sequence: "Ctrl+Return"
                onActivated: postButton.clicked()
            }
            Shortcut {  // Close
                // DialogのclosePolicyでEscで閉じられるけど、そのうち編集中の確認ダイアログを
                // 入れたいので別でイベント処理をする。onClosedで閉じるをキャンセルできなさそうなので。
                enabled: postDialog.visible && ! postButton.enabled && postDialog.activeFocus
                sequence: "Esc"
                onActivated: postDialogItem.close()
            }

            SystemTool {
                id: systemTool
            }
            RecordOperator {
                id: createRecord
                onProgressMessageChanged: {
                    if (postDialogItem.dialog_no < 0) return
                    if (progressMessage.length > 0) {
                        postDialogItem.requestNotifyProgress("postDialog_" + postDialogItem.dialog_no, "createRecord",
                                                             postText.text, progressMessage, true)
                    } else {
                        postDialogItem.requestClearProgress("postDialog_" + postDialogItem.dialog_no, "createRecord")
                    }
                }
                onFinished: (success) => {
                    if(success){
                        if (postDialogItem.dialog_no >= 0) {
                            postDialogItem.requestClearProgress("postDialog_" + postDialogItem.dialog_no, "createRecord")
                        }
                        // postText.clear()
                        postDialogItem.closed()
                    }
                }
                onErrorOccurred: (code, message) => {
                    postDialog.open()
                    var row = accountCombo.currentIndex;
                    postDialogItem.errorOccurred(postDialogItem.accountModel.item(row, AccountListModel.UuidRole), code, message)
                }
            }
            ScheduledPostOperator {
                id: scheduledPost
                onProgressMessageChanged: {
                    if (postDialogItem.dialog_no < 0) return
                    if (progressMessage.length > 0) {
                        postDialogItem.requestNotifyProgress("postDialog_" + postDialogItem.dialog_no, "scheduledPost",
                                                             postText.text, progressMessage, true)
                    } else {
                        postDialogItem.requestClearProgress("postDialog_" + postDialogItem.dialog_no, "scheduledPost")
                    }
                }
                onFinished: (success, id, scheduled_at) => {
                    if(success){
                        if (postDialogItem.dialog_no >= 0) {
                            postDialogItem.requestClearProgress("postDialog_" + postDialogItem.dialog_no, "scheduledPost")
                        }
                        // 未認可でも予約はできるが、そのままだと投稿は失敗するので知らせる
                        var auth_code = scheduledPost.checkSchedulerAuthorization(scheduled_at)
                        postDialogItem.scheduled(postDialogItem.currentAccountUuid(), scheduled_at,
                                                 scheduledPost.checkMessage(auth_code),
                                                 auth_code.length > 0 ? scheduledPost.schedulerAuthorizationUrl : "")
                        postDialogItem.closed()
                    }
                }
                onErrorOccurred: (code, message) => {
                    postDialog.open()
                    if(code === "USER_NOT_REGISTERED"){
                        // Chronoskyにアカウントを登録していない
                        schedulePopup.close()
                        chronoskyRegisterDialog.show("normal", qsTr("Scheduled post"),
                                                     qsTr("To schedule posts, please sign up for Chronosky with this account in your browser."))
                        return
                    }
                    postDialogItem.errorOccurred(postDialogItem.currentAccountUuid(), code, message)
                }
            }
            MochottLinkOperator {
                id: mochottLink
                property bool postAfterCheck: false
                onFinished: (success) => {
                    if(!success){
                        return
                    }
                    if(mochottLink.ready){
                        postDialogItem.mochottWaiting = false
                        if(mochottLink.postAfterCheck){
                            postDialogItem.submitPost()
                        }
                    }else if(!postDialogItem.mochottWaiting){
                        if(mochottLink.authorizeUrl.length > 0){
                            mochottConnectDialog.open()
                        }else{
                            postDialogItem.errorOccurred(postDialogItem.currentAccountUuid(), "MochottAuthorizeUrlInvalid",
                                                         qsTr("Could not get the page to link your account with mochott."))
                        }
                    }
                }
                onErrorOccurred: (code, message) => {
                    postDialogItem.errorOccurred(postDialogItem.currentAccountUuid(), code, message)
                }
            }
            Connections {
                target: Qt.application
                function onStateChanged() {
                    // ブラウザから戻ってきたら連携できたか確かめる(投稿はしない)
                    if(Qt.application.state === Qt.ApplicationActive &&
                            postDialogItem.mochottWaiting && !mochottLink.running){
                        postDialogItem.checkMochottLink(false)
                    }
                    // ブラウザから戻ってきたらスケジューラの認可の状態を取り直す
                    if(Qt.application.state === Qt.ApplicationActive &&
                            postDialogItem.schedulerAuthorizationWaiting && !scheduledPost.running){
                        postDialogItem.schedulerAuthorizationWaiting = false
                        scheduledPost.loadUsage()
                    }
                }
            }
            DraftOperator {
                id: draftOperator
                onProgressMessageChanged: {
                    if (postDialogItem.dialog_no < 0) return
                    if (progressMessage.length > 0) {
                        postDialogItem.requestNotifyProgress("postDialog_" + postDialogItem.dialog_no, "draftOperator",
                                                             postText.text, progressMessage, true)
                    } else {
                        postDialogItem.requestClearProgress("postDialog_" + postDialogItem.dialog_no, "draftOperator")
                    }
                }
                onFinishedCreateDraft: (success, id) => {
                    if(success){
                        // 下書きから参照されるので編集済みの画像を残す
                        // （下書きの作成に失敗したときは引き続き削除の対象にする）
                        embedImageListModel.keepEditedFiles()
                        if (postDialogItem.dialog_no >= 0) {
                            postDialogItem.requestClearProgress("postDialog_" + postDialogItem.dialog_no, "draftOperator")
                        }
                        postDialogItem.closed()
                    }
                }
                onErrorOccurred: (code, message) => {
                    postDialog.open()
                    var row = accountCombo.currentIndex;
                    postDialogItem.errorOccurred(postDialogItem.accountModel.item(row, AccountListModel.UuidRole), code, message)
                }
            }

            LanguageListModel {
                id: languageListModel
            }
            ExternalLink {
                id: externalLink
            }
            FeedGeneratorLink {
                id: feedGeneratorLink
            }
            ListLink {
                id: listLink
            }
            PostLink {
                id: postLink
                // リンクにポストのURLを入れて取得して引用になるケース用
                onValidChanged: {
                    if(postLink.valid){
                        postDialogItem.quoteCid = postLink.cid
                        postDialogItem.quoteUri = postLink.uri
                        postDialogItem.quoteAvatar = postLink.avatar
                        postDialogItem.quoteDisplayName = postLink.displayName
                        postDialogItem.quoteHandle = postLink.creatorHandle
                        postDialogItem.quoteIndexedAt = postLink.indexedAt
                        postDialogItem.quoteText = postLink.text
                    }
                }
            }
            PostLink {
                id: postLinkbyDraft
                // ドラフトから引用を復元したとき用
                onValidChanged: {
                    if(postLinkbyDraft.valid){
                        postDialogItem.quoteCid = postLinkbyDraft.cid
                        postDialogItem.quoteUri = postLinkbyDraft.uri
                        postDialogItem.quoteAvatar = postLinkbyDraft.avatar
                        postDialogItem.quoteDisplayName = postLinkbyDraft.displayName
                        postDialogItem.quoteHandle = postLinkbyDraft.creatorHandle
                        postDialogItem.quoteIndexedAt = postLinkbyDraft.indexedAt
                        postDialogItem.quoteText = postLinkbyDraft.text
                    }
                }
            }


            ScrollView {
                id: scrollView
                implicitWidth: mainLayout.width + postDialog.leftPadding
                implicitHeight: (mainLayout.height > postDialogItem.basisHeight) ? postDialogItem.basisHeight : mainLayout.height
                ScrollBar.vertical.policy: (mainLayout.height > postDialogItem.basisHeight) ? ScrollBar.AlwaysOn :ScrollBar.AlwaysOff
                clip: true
                Item {
                    implicitWidth: mainLayout.width
                    implicitHeight: mainLayout.height
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.SizeAllCursor
                        // 下に重なっているカラムのヘッダーなどにドラッグを奪われないようにする
                        preventStealing: true
                        drag.target: postDialogPosition
                        drag.minimumX: 0
                        drag.minimumY: 0
                        drag.maximumX: postDialogItem.parentWidth - postDialogPosition.width
                        drag.maximumY: postDialogItem.parentHeight - postDialogPosition.height
                        onPressed: postText.forceActiveFocus()
                    }
                    ColumnLayout {
                        id: mainLayout
                        Frame {
                            id: replyFrame
                            Layout.preferredWidth: postText.width
                            Layout.maximumHeight: 200 * AdjustedValues.ratio
                            visible: postDialogItem.postType === "reply"
                            clip: true
                            ColumnLayout {
                                anchors.fill: parent
                                RowLayout {
                                    AvatarImage {
                                        id: replyAvatarImage
                                        Layout.preferredWidth: AdjustedValues.i16
                                        Layout.preferredHeight: AdjustedValues.i16
                                        source: postDialogItem.replyAvatar
                                    }
                                    Author {
                                        layoutWidth: replyFrame.width - replyFrame.padding * 2 - replyAvatarImage.width - parent.spacing
                                        displayName: postDialogItem.replyDisplayName
                                        handle: postDialogItem.replyHandle
                                        indexedAt: postDialogItem.replyIndexedAt
                                    }
                                }
                                Label {
                                    Layout.preferredWidth: postText.width - replyFrame.padding * 2
                                    wrapMode: Text.Wrap
                                    font.pointSize: AdjustedValues.f8
                                    text: postDialogItem.replyText
                                }
                            }
                        }

                        RowLayout {
                            ComboBox {
                                id: accountCombo
                                Layout.preferredWidth: 250 * AdjustedValues.ratio + AdjustedValues.i24
                                Layout.preferredHeight: implicitHeight * AdjustedValues.ratio
                                enabled: !createRecord.running
                                font.pointSize: AdjustedValues.f10
                                textRole: "handle"
                                valueRole: "did"
                                delegate: ItemDelegate {
                                    id: accountItemDelegate
                                    required property int index
                                    required property string avatar
                                    required property string handle
                                    width: parent.width
                                    height: implicitHeight * AdjustedValues.ratio
                                    font.pointSize: AdjustedValues.f10
                                    onClicked: accountCombo.currentIndex = accountItemDelegate.index
                                    AccountLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        source: accountItemDelegate.avatar
                                        handle: accountItemDelegate.handle
                                    }
                                }
                                contentItem: AccountLayout {
                                    id: accountAvatarLayout
                                    width: parent.width
                                    height: parent.height
                                    leftMargin: 10
                                    handle: accountCombo.displayText
                                }

                                onCurrentIndexChanged: {
                                    postDialogItem.mochottWaiting = false
                                    mochottLink.reset()
                                    var row = accountCombo.currentIndex
                                    if(row >= 0){
                                        var uuid = postDialogItem.accountModel.item(row, AccountListModel.UuidRole)
                                        accountAvatarLayout.source =
                                        postDialogItem.accountModel.item(row, AccountListModel.AvatarRole)
                                        const langs = postDialogItem.accountModel.item(row, AccountListModel.PostLanguagesRole)
                                        languageSelectionDialog.setSelectedLanguages(langs)
                                        postLanguagesButton.setLanguageText(langs)
                                        selectThreadGateDialog.initialQuoteEnabled = postDialogItem.accountModel.item(row, AccountListModel.PostGateQuoteEnabledRole)
                                        selectThreadGateDialog.initialType = postDialogItem.accountModel.item(row, AccountListModel.ThreadGateTypeRole)
                                        selectThreadGateDialog.initialOptions = postDialogItem.accountModel.item(row, AccountListModel.ThreadGateOptionsRole)
                                        // リプライ制限のダイアログを開かずにポストするときのため選択済みにも設定する
                                        selectThreadGateDialog.selectedQuoteEnabled = selectThreadGateDialog.initialQuoteEnabled
                                        selectThreadGateDialog.selectedType = selectThreadGateDialog.initialType
                                        selectThreadGateDialog.selectedOptions = selectThreadGateDialog.initialOptions
                                        // 入力中にアカウントを切り替えるかもなので選んだ時に設定する
                                        mentionSuggestionView.setAccount(uuid)
                                        // エラーで再表示したときに同じアカウントが選ばれるように保存しておく
                                        postDialogItem.defaultAccountUuid = uuid
                                    }
                                }
                            }
                            Item {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 1
                            }
                            IconButton {
                                id: threadGateButton
                                enabled: !createRecord.running && (postDialogItem.postType !== "reply")
                                iconSource: "../images/thread.png"
                                toolTipText: qsTr("Who can reply")
                                iconSize: AdjustedValues.i18
                                flat: true
                                foreground: (selectThreadGateDialog.selectedType !== "everybody" || !selectThreadGateDialog.selectedQuoteEnabled)
                                            ? Material.accent : Material.foreground
                                onClicked: {
                                    var row = accountCombo.currentIndex;
                                    if(selectThreadGateDialog.account.set(postDialogItem.accountModel,
                                                                          postDialogItem.accountModel.item(row, AccountListModel.UuidRole))){
                                        selectThreadGateDialog.initialQuoteEnabled = selectThreadGateDialog.selectedQuoteEnabled
                                        selectThreadGateDialog.initialType = selectThreadGateDialog.selectedType
                                        selectThreadGateDialog.initialOptions = selectThreadGateDialog.selectedOptions
                                        selectThreadGateDialog.open()
                                    }
                                }
                            }

                            IconButton {
                                id: postLanguagesButton
                                enabled: !createRecord.running
                                iconSource: "../images/language.png"
                                toolTipText: qsTr("Post languages")
                                iconSize: AdjustedValues.i18
                                flat: true
                                onClicked: {
                                    languageSelectionDialog.setSelectedLanguages(
                                        postDialogItem.accountModel.item(accountCombo.currentIndex, AccountListModel.PostLanguagesRole)
                                        )
                                    languageSelectionDialog.open()
                                }

                                function setLanguageText(post_langs){
                                    var langs = languageListModel.convertLanguageNames(post_langs)
                                    var lang_str = ""
                                    for(var i=0;i<langs.length;i++){
                                        if(lang_str.length > 0){
                                            lang_str += ", "
                                        }
                                        lang_str += langs[i]
                                    }
                                    if(lang_str.length > 13){
                                        lang_str = lang_str.substring(0, 10) + "..."
                                    }
                                    iconText = lang_str
                                }
                            }
                        }

                        Item {
                            id: postTextFrame
                            z: 99   // MentionSuggetionViewを最前に表示するため
                            Layout.preferredWidth: postDialogItem.editorMinimumWidth * AdjustedValues.ratio
                            Layout.preferredHeight: postDialogItem.editorMinimumHeight * AdjustedValues.ratio
                        ScrollView {
                            anchors.fill: parent
                            TextArea {
                                id: postText
                                verticalAlignment: TextInput.AlignTop
                                enabled: !createRecord.running
                                wrapMode: TextInput.WordWrap
                                selectByMouse: true
                                font.pointSize: AdjustedValues.f10
                                property int realTextLength: systemTool.countText(text)
                                property int byteLength: postDialogItem.longPostMode ? systemTool.countBytes(text) : 0
                                onTextChanged: mentionSuggestionView.reload(getText(0, cursorPosition))
                                Keys.onPressed: (event) => {
                                    if(mentionSuggestionView.visible){
                                        // console.log("Key(v):" + event.key)
                                        if(event.key === Qt.Key_Up){
                                            mentionSuggestionView.up()
                                            event.accepted = true
                                        }else if(event.key === Qt.Key_Down){
                                            mentionSuggestionView.down()
                                            event.accepted = true
                                        }else if(event.key === Qt.Key_Enter ||
                                                 event.key === Qt.Key_Return){
                                            mentionSuggestionView.accept()
                                            event.accepted = true
                                        }else if(event.key === Qt.Key_Escape){
                                            mentionSuggestionView.clear()
                                        }
                                    }else{
                                        // console.log("Key(n):" + event.key)
                                        if(event.key === Qt.Key_Space && (event.modifiers & Qt.ControlModifier)){
                                            mentionSuggestionView.reload(getText(0, cursorPosition))
                                            event.accepted = true
                                        }
                                    }
                                }
                                MentionSuggestionView {
                                    id: mentionSuggestionView
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    onVisibleChanged: {
                                        var rect = postText.positionToRectangle(postText.cursorPosition)
                                        y = rect.y + rect.height + 2
                                    }
                                    onSelected: (handle) => {
                                        var after = replaceText(postText.text, postText.cursorPosition, handle)
                                        if(after !== postText.text){
                                            postText.text = after
                                            postText.cursorPosition = postText.text.length
                                        }
                                    }
                                }
                            }
                        }
                        Canvas {
                            id: postTextResizeHandle
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            width: AdjustedValues.i12
                            height: AdjustedValues.i12
                            property color lineColor: Material.color(Material.Grey)
                            onLineColorChanged: requestPaint()
                            onPaint: {
                                var ctx = getContext("2d")
                                ctx.reset()
                                ctx.strokeStyle = lineColor
                                ctx.lineWidth = 1
                                ctx.beginPath()
                                for(var i = 1; i <= 3; i++){
                                    var d = width * i / 3
                                    ctx.moveTo(width - d, height)
                                    ctx.lineTo(width, height - d)
                                }
                                ctx.stroke()
                            }
                            MouseArea {
                                // ハンドルの外側まで掴めるように少し広げる
                                anchors.fill: parent
                                anchors.margins: -4
                                cursorShape: Qt.SizeFDiagCursor
                                preventStealing: true
                                property point startScenePos
                                property size startSize
                                onPressed: (mouse) => {
                                    startScenePos = mapToItem(null, mouse.x, mouse.y)
                                    startSize = Qt.size(postTextFrame.width / AdjustedValues.ratio,
                                                        postTextFrame.height / AdjustedValues.ratio)
                                }
                                onPositionChanged: (mouse) => {
                                    if(!pressed){
                                        return
                                    }
                                    // ハンドル自体が移動するのでシーン座標で差分をとる
                                    var pos = mapToItem(null, mouse.x, mouse.y)
                                    var applied = postDialogItem.fitEditorSize(
                                                startSize.width + (pos.x - startScenePos.x) / AdjustedValues.ratio,
                                                startSize.height + (pos.y - startScenePos.y) / AdjustedValues.ratio,
                                                false)
                                    postDialogItem.editorWidth = applied.width
                                    postDialogItem.editorHeight = applied.height
                                }
                                onReleased: postText.forceActiveFocus()
                                onDoubleClicked: {
                                    var applied = postDialogItem.fitEditorSize(
                                                postDialogItem.editorMinimumWidth,
                                                postDialogItem.editorMinimumHeight,
                                                false)
                                    postDialogItem.editorWidth = applied.width
                                    postDialogItem.editorHeight = applied.height
                                }
                            }
                        }
                        }

                        RowLayout {
                            Layout.preferredWidth: postText.width
                            visible: embedImageListModel.count === 0 &&
                                     addPollDialog.appliedOptions.length === 0
                            ScrollView {
                                Layout.fillWidth: true
                                clip: true
                                TextArea {
                                    id: addingExternalLinkUrlText
                                    selectByMouse: true
                                    font.pointSize: AdjustedValues.f10
                                    placeholderText: (postDialogItem.quoteValid === false) ?
                                                         qsTr("Link card URL, Custom feed URL, List URL, Post URL") :
                                                         qsTr("Link card URL")
                                }
                            }
                            IconButton {
                                id: externalLinkButton
                                iconSource: "../images/add.png"
                                toolTipText: qsTr("Add attachment")
                                enabled: addingExternalLinkUrlText.text.length > 0 &&
                                         !externalLink.running &&
                                         !feedGeneratorLink.running &&
                                         !postLink.running &&
                                         !listLink.running &&
                                         !createRecord.running
                                onClicked: {
                                    var uri = addingExternalLinkUrlText.text
                                    var row = accountCombo.currentIndex
                                    if(feedGeneratorLink.checkUri(uri, "feed") && !postDialogItem.quoteValid){
                                        feedGeneratorLink.setAccount(postDialogItem.accountModel.item(row, AccountListModel.UuidRole))
                                        feedGeneratorLink.getFeedGenerator(uri)
                                    }else if(listLink.checkUri(uri, "lists") && !postDialogItem.quoteValid){
                                        listLink.setAccount(postDialogItem.accountModel.item(row, AccountListModel.UuidRole))
                                        listLink.getList(uri)
                                    }else if(postLink.checkUri(uri, "post") && !postDialogItem.quoteValid && postDialogItem.postType !== "quote"){
                                        postLink.setAccount(postDialogItem.accountModel.item(row, AccountListModel.UuidRole))
                                        postLink.getPost(uri)
                                    }else{
                                        externalLink.getExternalLink(uri)

                                    }
                                }
                                BusyIndicator {
                                    anchors.fill: parent
                                    anchors.margins: 3
                                    visible: externalLink.running ||
                                             feedGeneratorLink.running ||
                                             postLink.running ||
                                             listLink.running
                                }
                                states: [
                                    State {
                                        when: externalLink.valid ||
                                              feedGeneratorLink.valid ||
                                              listLink.valid ||
                                              (postLink.valid && postDialogItem.postType !== "quote")
                                        PropertyChanges {
                                            target: externalLinkButton
                                            iconSource: "../images/delete.png"
                                            toolTipText: qsTr("Remove attachment")
                                            onClicked: {
                                                externalLink.clear()
                                                feedGeneratorLink.clear()
                                                listLink.clear()
                                                postLink.clear()
                                                if(postDialogItem.postType !== "quote"){
                                                    postDialogItem.quoteCid = ""
                                                    postDialogItem.quoteUri = ""
                                                    postDialogItem.quoteAvatar = ""
                                                    postDialogItem.quoteDisplayName = ""
                                                    postDialogItem.quoteHandle = ""
                                                    postDialogItem.quoteIndexedAt = ""
                                                    postDialogItem.quoteText = ""
                                                }
                                            }
                                        }
                                    }
                                ]
                            }
                        }
                        ExternalLinkCard {
                            Layout.preferredWidth: postText.width
                            // Layout.maximumHeight: 280 * AdjustedValues.ratio
                            visible: externalLink.valid
                            // 入力欄の幅を広げても既定幅のときの高さを超えないようにする
                            thumbMaximumHeight: postDialogItem.editorMinimumWidth * 0.5 * AdjustedValues.ratio

                            thumbImage.source: externalLink.thumbLocal
                            uriLabel.text: externalLink.uri
                            titleLabel.text: externalLink.title
                            descriptionLabel.text: externalLink.description
                        }
                        FeedGeneratorLinkCard {
                            Layout.preferredWidth: postText.width
                            visible: feedGeneratorLink.valid

                            avatarImage.source: feedGeneratorLink.avatar
                            displayNameLabel.text: feedGeneratorLink.displayName
                            creatorHandleLabel.text: feedGeneratorLink.creatorHandle
                            likeCountLabel.text: feedGeneratorLink.likeCount
                        }
                        ListLinkCard {
                            Layout.preferredWidth: postText.width
                            visible: listLink.valid
                            avatarImage.source: listLink.avatar
                            displayNameLabel.text: listLink.displayName
                            creatorHandleLabel.text: listLink.creatorHandle
                            descriptionLabel.text: listLink.description
                        }
                        PollOptions {
                            Layout.preferredWidth: postText.width
                            visible: addPollDialog.appliedOptions.length > 0
                            model: addPollDialog.appliedOptions
                        }

                        ScrollView {
                            Layout.preferredWidth: postText.width
                            Layout.preferredHeight: 102 * AdjustedValues.ratio + ScrollBar.horizontal.height + 1
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOn
                            visible: embedImageListModel.count > 0
                            enabled: !createRecord.running
                            clip: true
                            RowLayout {
                                spacing: 4 * AdjustedValues.ratio
                                Repeater {
                                    model: EmbedImageListModel {
                                        id: embedImageListModel
                                        property int adjustPostLength: count > 4 ? 5 + (Math.ceil(count / 4) + "").length : 0
                                    }
                                    delegate: ImageWithIndicator {
                                        id: additionalImages
                                        required property int index
                                        required property string uri
                                        required property string alt
                                        required property string number
                                        Layout.preferredWidth: 102 * AdjustedValues.ratio
                                        Layout.preferredHeight: 102 * AdjustedValues.ratio
                                        fillMode: Image.PreserveAspectCrop
                                        source: additionalImages.uri
                                        autoTransform: true
                                        TagLabel {
                                            anchors.left: parent.left
                                            anchors.bottom: parent.bottom
                                            anchors.margins: 3
                                            visible: additionalImages.alt.length > 0
                                            source: ""
                                            fontPointSize: AdjustedValues.f8
                                            text: "Alt"
                                        }
                                        TagLabel {
                                            anchors.right: parent.right
                                            anchors.bottom: parent.bottom
                                            anchors.margins: 3
                                            visible: additionalImages.number.length > 0
                                            source: ""
                                            fontPointSize: AdjustedValues.f8
                                            text: additionalImages.number
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: {
                                                imageEditDialog.editingIndex = additionalImages.index
                                                imageEditDialog.embedImage = additionalImages.uri
                                                imageEditDialog.embedAlt = additionalImages.alt
                                                imageEditDialog.open()
                                            }
                                        }
                                        IconButton {
                                            enabled: !createRecord.running
                                            width: AdjustedValues.b24
                                            height: AdjustedValues.b24
                                            anchors.top: parent.top
                                            anchors.right: parent.right
                                            anchors.margins: 5
                                            iconSource: "../images/delete.png"
                                            toolTipText: qsTr("Remove image")
                                            onClicked: embedImageListModel.remove(additionalImages.index)
                                        }
                                    }
                                }
                            }
                        }

                        Frame {
                            id: quoteFrame
                            Layout.preferredWidth: postText.width
                            Layout.maximumHeight: 200 * AdjustedValues.ratio
                            visible: postDialogItem.quoteValid
                            clip: true
                            ColumnLayout {
                                Layout.preferredWidth: postText.width
                                RowLayout {
                                    AvatarImage {
                                        id: quoteAvatarImage
                                        Layout.preferredWidth: AdjustedValues.i16
                                        Layout.preferredHeight: AdjustedValues.i16
                                        source: postDialogItem.quoteAvatar
                                    }
                                    Author {
                                        layoutWidth: postText.width - quoteFrame.padding * 2 - quoteAvatarImage.width - parent.spacing
                                        displayName: postDialogItem.quoteDisplayName
                                        handle: postDialogItem.quoteHandle
                                        indexedAt: postDialogItem.quoteIndexedAt
                                    }
                                }
                                Label {
                                    Layout.preferredWidth: postText.width - quoteFrame.padding * 2
                                    wrapMode: Text.Wrap
                                    font.pointSize: AdjustedValues.f8
                                    text: postDialogItem.quoteText
                                    BusyIndicator {
                                        implicitWidth: AdjustedValues.i36
                                        implicitHeight: AdjustedValues.i36
                                        anchors.centerIn: parent
                                        visible: postLinkbyDraft.running && postDialogItem.quoteHandle.length === 0
                                    }
                                }
                            }
                        }

                        Label {
                            Layout.preferredWidth: postText.width
                            visible: postDialogItem.longPostMode
                            wrapMode: Text.Wrap
                            font.pointSize: AdjustedValues.f8
                            color: (postDialogItem.longPostAvailable && !postDialogItem.scheduleMode) ? Material.foreground : Material.color(Material.Red)
                            text: postDialogItem.scheduleMode ?
                                      qsTr("A long post cannot be scheduled. To schedule it, shorten it to 300 characters or less.") :
                                  !postDialogItem.longPostAvailable ?
                                      qsTr("A long post cannot be combined with a poll or more than 10 images, and must be within 100,000 bytes.") :
                                      postDialogItem.mochottWaiting ?
                                          qsTr("After linking your account with mochott in your browser, press Long post again.") :
                                          qsTr("Posts over 300 characters are posted as a long post with mochott. To post normally, shorten it to 300 characters or less.")
                        }

                        RowLayout {
                            spacing: 0
                            Button {
                                enabled: !createRecord.running
                                flat: true
                                font.pointSize: AdjustedValues.f10
                                text: qsTr("Cancel")
                                onClicked: {
                                    if(postButton.enabled && postDialogItem.postType !== "reply"){
                                        // 下書き保存
                                        draftConfirmationDialog.open()
                                    }else{
                                        postDialogItem.close()
                                    }
                                }
                            }
                            Item {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 1
                            }
                            IconButton {
                                id: selfLabelsButton
                                enabled: !createRecord.running
                                iconSource: "../images/labeling.png"
                                toolTipText: qsTr("Self labels")
                                iconSize: AdjustedValues.i18
                                flat: true
                                foreground: value.length > 0 ? Material.accent : Material.foreground
                                onClicked: selfLabelPopup.popup()
                                property string value: ""
                                SelfLabelPopup {
                                    id: selfLabelPopup
                                    onTriggered: (value, text) => {
                                        if(value.length > 0){
                                            selfLabelsButton.value = value
                                            selfLabelsButton.iconText = text
                                        }else{
                                            selfLabelsButton.value = ""
                                            selfLabelsButton.iconText = ""
                                        }
                                    }
                                    onClosed: postText.forceActiveFocus()
                                }
                            }
                            IconButton {
                                enabled: addPollDialog.appliedOptions.length === 0 &&
                                         !createRecord.running &&
                                         !externalLink.valid &&
                                         !feedGeneratorLink.valid &&
                                         !listLink.valid &&
                                         !embedImageListModel.running
                                iconSource: "../images/add_image.png"
                                toolTipText: qsTr("Add images")
                                iconSize: AdjustedValues.i18
                                flat: true
                                onClicked: {
                                    if(fileDialog.prevFolder.length > 0){
                                        fileDialog.folder = fileDialog.prevFolder
                                    }
                                    fileDialog.open()
                                }
                            }
                            IconButton {
                                enabled: !createRecord.running &&
                                         !postDialogItem.scheduleMode &&
                                         !externalLink.valid &&
                                         !feedGeneratorLink.valid &&
                                         !listLink.valid &&
                                         !embedImageListModel.count > 0 &&
                                         !embedImageListModel.running
                                iconSource: "../images/chart.png"
                                toolTipText: qsTr("Add poll")
                                iconSize: AdjustedValues.i18
                                foreground: addPollDialog.appliedOptions.length > 0 ? Material.accent : Material.foreground
                                flat: true
                                onClicked: {
                                    addPollDialog.open()
                                }
                            }
                            IconButton {
                                id: scheduleButton
                                // 投票はChronoskyで予約できない
                                enabled: addPollDialog.appliedOptions.length === 0 &&
                                         !createRecord.running &&
                                         !scheduledPost.running
                                iconSource: "../images/schedule.png"
                                iconText: postDialogItem.scheduleMode ?
                                              Qt.formatDateTime(postDialogItem.scheduledAt, "MM/dd hh:mm") : ""
                                toolTipText: qsTr("Schedule post")
                                iconSize: AdjustedValues.i18
                                foreground: postDialogItem.scheduleMode ? Material.accent : Material.foreground
                                flat: true
                                onClicked: postDialogItem.openSchedulePopup()
                                Popup {
                                    id: schedulePopup
                                    y: -height
                                    onOpened: scheduleDateTimePicker.forceLayout()
                                    onClosed: postText.forceActiveFocus()
                                    property string checkCode: {
                                        // 利用状況を取得したら確認し直す
                                        var loaded = scheduledPost.usageLoaded
                                        return scheduledPost.checkSchedule(scheduleDateTimePicker.value,
                                                                           embedImageListModel.count)
                                    }
                                    property string authorizationCode: {
                                        // 認可の状態を取得したら確認し直す
                                        var known = scheduledPost.schedulerAuthorizationKnown
                                        var authorized = scheduledPost.schedulerAuthorized
                                        return scheduledPost.checkSchedulerAuthorization(scheduleDateTimePicker.value)
                                    }
                                    ColumnLayout {
                                        Label {
                                            font.pointSize: AdjustedValues.f10
                                            text: qsTr("Schedule post with Chronosky")
                                        }
                                        ScheduleDateTimePicker {
                                            id: scheduleDateTimePicker
                                        }
                                        Label {
                                            Layout.preferredWidth: scheduleDateTimePicker.width
                                            wrapMode: Text.Wrap
                                            font.pointSize: AdjustedValues.f8
                                            text: !scheduledPost.usageLoaded ? "" :
                                                  qsTr("Plan: %1, Scheduled: %2/%3, This month: %4/%5")
                                                  .arg(scheduledPost.planName)
                                                  .arg(scheduledPost.pendingPostsCount)
                                                  .arg(scheduledPost.pendingPostsLimit)
                                                  .arg(scheduledPost.monthlyPostsCount)
                                                  .arg(scheduledPost.monthlyPostsLimit)
                                        }
                                        Label {
                                            Layout.preferredWidth: scheduleDateTimePicker.width
                                            visible: text.length > 0
                                            wrapMode: Text.Wrap
                                            font.pointSize: AdjustedValues.f8
                                            color: Material.color(Material.Red)
                                            text: scheduledPost.checkMessage(schedulePopup.checkCode)
                                        }
                                        RowLayout {
                                            Layout.preferredWidth: scheduleDateTimePicker.width
                                            visible: schedulePopup.authorizationCode.length > 0
                                            Label {
                                                Layout.fillWidth: true
                                                wrapMode: Text.Wrap
                                                font.pointSize: AdjustedValues.f8
                                                color: Material.color(Material.Orange)
                                                text: scheduledPost.checkMessage(schedulePopup.authorizationCode)
                                            }
                                            Button {
                                                font.pointSize: AdjustedValues.f8
                                                text: qsTr("Authorize")
                                                onClicked: {
                                                    postDialogItem.schedulerAuthorizationWaiting = true
                                                    Qt.openUrlExternally(scheduledPost.schedulerAuthorizationUrl)
                                                }
                                            }
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Button {
                                                flat: true
                                                font.pointSize: AdjustedValues.f10
                                                text: qsTr("Scheduled posts")
                                                onClicked: {
                                                    schedulePopup.close()
                                                    postDialogItem.requestOpenScheduledPostList(postDialogItem.currentAccountUuid())
                                                }
                                            }
                                            Item {
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: 1
                                            }
                                            Button {
                                                visible: postDialogItem.scheduleMode
                                                flat: true
                                                font.pointSize: AdjustedValues.f10
                                                text: qsTr("Clear")
                                                onClicked: {
                                                    postDialogItem.scheduledAt = null
                                                    schedulePopup.close()
                                                }
                                            }
                                            Button {
                                                flat: true
                                                font.pointSize: AdjustedValues.f10
                                                text: qsTr("Cancel")
                                                onClicked: schedulePopup.close()
                                            }
                                            Button {
                                                enabled: schedulePopup.checkCode.length === 0 &&
                                                         !scheduledPost.running
                                                font.pointSize: AdjustedValues.f10
                                                text: qsTr("Set")
                                                onClicked: {
                                                    postDialogItem.scheduledAt = scheduleDateTimePicker.value
                                                    schedulePopup.close()
                                                }
                                                BusyIndicator {
                                                    anchors.fill: parent
                                                    anchors.margins: 3
                                                    visible: scheduledPost.running
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            Label {
                                Layout.leftMargin: 5
                                Layout.alignment: Qt.AlignVCenter
                                font.pointSize: AdjustedValues.f8
                                text: 300 - embedImageListModel.adjustPostLength - postText.realTextLength
                            }
                            ProgressCircle {
                                Layout.leftMargin: 5
                                Layout.preferredWidth: AdjustedValues.i24
                                Layout.preferredHeight: AdjustedValues.i24
                                Layout.alignment: Qt.AlignVCenter
                                from: 0
                                to: 300 - embedImageListModel.adjustPostLength
                                value: postText.realTextLength
                            }
                            Button {
                                id: postButton
                                Layout.alignment: Qt.AlignRight
                                enabled: postText.text.length > 0 &&
                                         (!postDialogItem.longPostMode || postDialogItem.longPostAvailable) &&
                                         // 長文投稿は予約できない
                                         !(postDialogItem.scheduleMode && postDialogItem.longPostMode) &&
                                         !createRecord.running &&
                                         !scheduledPost.running &&
                                         !mochottLink.running &&
                                         !externalLink.running &&
                                         !feedGeneratorLink.running &&
                                         !listLink.running
                                font.pointSize: AdjustedValues.f10
                                // 300文字を超えたらmochottの長文ポストになることをボタンで示す
                                text: postDialogItem.scheduleMode ? qsTr("Schedule") :
                                      postDialogItem.longPostMode ? qsTr("Long post") : qsTr("Post")
                                onClicked: {
                                    if(postDialogItem.scheduleMode){
                                        postDialogItem.submitScheduledPost()
                                    }else if(postDialogItem.longPostMode && !mochottLink.ready){
                                        postDialogItem.checkMochottLink(true)
                                    }else{
                                        postDialogItem.submitPost()
                                    }
                                }
                                BusyIndicator {
                                    anchors.fill: parent
                                    anchors.margins: 3
                                    visible: createRecord.running || scheduledPost.running || mochottLink.running
                                }
                            }
                            IconButton {
                                enabled: !postButton.enabled
                                iconSource: "../images/draft.png"
                                toolTipText: qsTr("Drafts")
                                iconSize: AdjustedValues.i18
                                flat: true
                                onClicked: {
                                    var row = accountCombo.currentIndex;
                                    selectDraftDialog.clear()
                                    if(selectDraftDialog.account.set(postDialogItem.accountModel,
                                                                     postDialogItem.accountModel.item(row, AccountListModel.UuidRole))){
                                        selectDraftDialog.open()
                                    }
                                }
                            }
                        }
                    }
                    DragAndDropArea {
                        anchors.fill: parent
                        anchors.margins: -5
                        onDropped: (urls) => embedImageListModel.append(urls)
                    }
                }
            }

            P.FileDialog {
                id: fileDialog
                title: qsTr("Select contents")
                visible: false
                fileMode : P.FileDialog.OpenFiles
                nameFilters: ["Image files (*.jpg *.jpeg *.png *.gif)"
                    , "All files (*)"]
                onAccepted: {
                    //選択されたファイルをすべて追加
                    prevFolder = folder

                    var new_files = []
                    for(var i=0; i<files.length; i++){
                        new_files.push(files[i])
                    }
                    embedImageListModel.append(new_files)
                }
                property string prevFolder
            }

            LanguageSelectionDialog {
                id: languageSelectionDialog
                onAccepted: {
                    postDialogItem.accountModel.update(accountCombo.currentIndex, AccountListModel.PostLanguagesRole, selectedLanguages)
                    postLanguagesButton.setLanguageText(selectedLanguages)
                }
            }

            ImageEditDialog {
                id: imageEditDialog
                property int editingIndex: -1
                onAccepted: {
                    if(imageEditDialog.editedImage.length > 0){
                        embedImageListModel.replaceImage(editingIndex, imageEditDialog.editedImage)
                    }
                    embedImageListModel.updateAlt(editingIndex, imageEditDialog.embedAlt)
                }
            }

            SelectThreadGateDialog {
                id: selectThreadGateDialog

                onAccepted: {

                }
                onClosed: postText.forceActiveFocus()
            }

            AddPollDialog {
                id: addPollDialog
                onAccepted: {

                }
            }

            SelectDraftDialog {
                id: selectDraftDialog
                parentHeight: postDialogItem.parentHeight
                property string appliedDraftId: ""

                onAccepted: {
                    var idx = selectDraftDialog.selectedIndex
                    if(idx >= 0){
                        // 適用したID
                        selectDraftDialog.appliedDraftId = selectDraftDialog.draftModel.item(idx, DraftListModel.IdRole)

                        // テキスト
                        postText.text = selectDraftDialog.draftModel.item(idx, DraftListModel.PrimaryTextRole)

                        // 言語設定
                        var langs = selectDraftDialog.draftModel.item(idx, DraftListModel.LangsRole)
                        languageSelectionDialog.setSelectedLanguages(langs)
                        postLanguagesButton.setLanguageText(langs)

                        // セルフラベル
                        var labels = selectDraftDialog.draftModel.item(idx, DraftListModel.PrimaryLabelsRole)
                        if(labels.length > 0){
                            selfLabelsButton.value = labels[0]
                            selfLabelsButton.iconText = selfLabelPopup.getText(labels[0])
                        }

                        // 画像のクリアと追加
                        embedImageListModel.clear()
                        var imagePaths = selectDraftDialog.draftModel.item(idx, DraftListModel.PrimaryEmbedImagesPathsRole)
                        var imageAlts = selectDraftDialog.draftModel.item(idx, DraftListModel.PrimaryEmbedImagesAltsRole)
                        if(imagePaths.length > 0){
                            embedImageListModel.append(imagePaths)
                            // Altテキストの設定
                            for(var i=0; i<imagePaths.length && i<imageAlts.length; i++){
                                embedImageListModel.updateAlt(i, imageAlts[i])
                            }
                        }

                        // 外部リンク
                        var externals = selectDraftDialog.draftModel.item(idx, DraftListModel.PrimaryEmbedExternalsRole)
                        if(externals.length > 0){
                            addingExternalLinkUrlText.text = externals[0]
                        } else {
                            addingExternalLinkUrlText.text = ""
                        }

                        // 引用ポスト
                        postDialogItem.quoteCid = ""
                        postDialogItem.quoteUri = ""
                        postDialogItem.quoteAvatar = ""
                        postDialogItem.quoteDisplayName = ""
                        postDialogItem.quoteHandle = ""
                        postDialogItem.quoteIndexedAt = ""
                        postDialogItem.quoteText = ""
                        var recordUris = selectDraftDialog.draftModel.item(idx, DraftListModel.PrimaryEmbedRecordsUrisRole)
                        var recordCids = selectDraftDialog.draftModel.item(idx, DraftListModel.PrimaryEmbedRecordsCidsRole)
                        if(recordUris.length > 0 && recordCids.length > 0){
                            postDialogItem.quoteCid = recordCids[0]
                            postDialogItem.quoteUri = recordUris[0]
                            // 引用ポストの詳細情報を取得
                            var row = accountCombo.currentIndex
                            if(row >= 0){
                                postDialogItem.postType = "quote"
                                postLinkbyDraft.clear()
                                postLinkbyDraft.setAccount(postDialogItem.accountModel.item(row, AccountListModel.UuidRole))
                                postLinkbyDraft.getPost(recordUris[0])
                            }
                        } else if(postDialogItem.postType !== "quote"){
                            // 引用がない場合はクリア（ただし、postTypeがquoteの場合は既存の引用を保持）
                            postDialogItem.postType = "normal"
                        }

                        // ThreadGateとPostGateの設定
                        var quoteEnabled = selectDraftDialog.draftModel.item(idx, DraftListModel.PostgateEmbeddingRulesRole)
                        var threadGateType = selectDraftDialog.draftModel.item(idx, DraftListModel.ThreadGateTypeRole)
                        var threadGateRules = selectDraftDialog.draftModel.item(idx, DraftListModel.ThreadGateRulesRole)
                        selectThreadGateDialog.selectedQuoteEnabled = quoteEnabled
                        selectThreadGateDialog.selectedType = threadGateType
                        selectThreadGateDialog.selectedOptions = threadGateRules
                    }
                }
            }

            MessageDialog {
                id: chronoskyRegisterDialog
                useCancel: true
                acceptButtonText: qsTr("Open Chronosky")
                onAccepted: Qt.openUrlExternally("https://chronosky.app/")
            }

            MochottConnectDialog {
                id: mochottConnectDialog
                onAccepted: {
                    postDialogItem.mochottWaiting = true
                    Qt.openUrlExternally(mochottLink.authorizeUrl)
                }
            }

            DraftConfirmationDialog {
                id: draftConfirmationDialog
                onDiscarded: postDialogItem.close()
                onRejected: {}
                onAccepted: {
                    postDialog.close()

                    var row = accountCombo.currentIndex;
                    draftOperator.setAccount(postDialogItem.accountModel.item(row, AccountListModel.UuidRole))
                    draftOperator.clear()
                    draftOperator.setText(postText.text)
                    draftOperator.setPostLanguages(languageSelectionDialog.selectedLanguages)
                    if(postDialogItem.postType !== "reply"){
                        // replyのときは制限の設定はできない
                        draftOperator.setThreadGate(selectThreadGateDialog.selectedType, selectThreadGateDialog.selectedOptions)
                        draftOperator.setPostGate(selectThreadGateDialog.selectedQuoteEnabled, [])
                    }
                    if(postDialogItem.quoteValid){
                        draftOperator.setQuote(postDialogItem.quoteCid, postDialogItem.quoteUri)
                    }
                    if(selfLabelsButton.value.length > 0){
                        draftOperator.setSelfLabels([selfLabelsButton.value])
                    }
                    draftOperator.setExternalLink(addingExternalLinkUrlText.text)
                    if(embedImageListModel.count > 0){
                        draftOperator.setImages(embedImageListModel.uris(), embedImageListModel.alts())
                    }
                    draftOperator.createDraft()
                }
            }
        }
    }
}
