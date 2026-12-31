pragma ComponentBehavior: Bound
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.recordoperator 1.0
import tech.relog.hagoromo.accountlistmodel 1.0
import tech.relog.hagoromo.columnlistmodel 1.0
import tech.relog.hagoromo.listslistmodel 1.0
import tech.relog.hagoromo.systemtool 1.0
import tech.relog.hagoromo.singleton 1.0

import "controls"
import "data"
import "dialogs"
import "view"
import "parts"
import "compat"

ApplicationWindow {
    id: appWindow
    width: 900
    height: 700
    minimumWidth: 900 * AdjustedValues.ratioHalf
    minimumHeight: 700 * AdjustedValues.ratioHalf
    visible: true
    title: "羽衣 -Hagoromo-"

    Material.theme: settingDialog.settings.theme
    Material.accent: settingDialog.settings.accent
    // SystemTools::updateFont()で裏からすべてのフォントを変更出来れば良いが
    // Componentの内容を動的に読み込むケースに対応するため、ここを使用する
    // 逆にこの設定はListViewの内容へ反映されない
    font.family: settingDialog.settings.fontFamily.length > 0 ? settingDialog.settings.fontFamily : font.family

    property bool visibleDialogs: imageFullView.visible ||
                                  messageDialog.visible ||
                                  logViewDialog.visible ||
                                  selectThreadGateDialog.visible ||
                                  addMutedWordDialog.visible ||
                                  editProfileDialog.visible ||
                                  editPostDialog.visible ||
                                  addListDialog.visible ||
                                  addToListDialog.visible ||
                                  reportMessageDialog.visible ||
                                  reportAccountDialog.visible ||
                                  reportDialog.visible ||
                                  columnsettingDialog.visible ||
                                  discoverFeedsDialog.visible ||
                                  accountDialog.visible ||
                                  addColumnDialog.visible ||
                                  searchDialog.visible ||
                                  settingDialog.visible ||
                                  postDialogRepeater.working

    function editPost(account_uuid, source, callback) {
        if(source.uri && editPostDialog.account.set(accountListModel, account_uuid)){
            editPostDialog.source = source
            editPostDialog.callback = callback
            editPostDialog.open()
        }
    }

    function errorHandler(account_uuid, code, message) {
        // OAuthのアクセストークンの期限切れはinvalid_tokenで返る
        if((code === "ExpiredToken" || code === "invalid_token") && account_uuid.length > 0){
            accountListModel.refreshAccountSession(account_uuid)
        }else if(message.length === 0){
        }else{
            var row = accountListModel.indexAt(account_uuid)
            var handle = ""
            if(row >= 0){
                handle = accountListModel.item(row, AccountListModel.HandleRole)
            }
            if(code === "OAuthLoginRequired"){
                // OAuthのセッションが切れたので再ログインが必要
                message = qsTr("The login session has expired. Please log in again from the account management.")
            }
            console.log("ERROR: " + handle + "(" + account_uuid + ") " + code + ":" + message)
            message += "\n\n@" + handle
            errorNotificationManager.notify(code, message)
        }
    }

    SettingsC {
        //        property alias x: appWindow.x
        //        property alias y: appWindow.y
        property alias width: appWindow.width
        property alias height: appWindow.height
    }
    QtObject {
        id: translatorChanger
        objectName: "translatorChanger"
        signal triggered(string lang)
    }

    SystemTool {
        id: systemTool
    }
    RecordOperator {
        id: recordOperator
        onFinished: (success) => {}
        onErrorOccurred: (code, message) => appWindow.errorHandler(recordOperator.accountUuid(), code, message)
    }

    ApplicationShortcut {
        enabled: !appWindow.visibleDialogs
        postDialogShortcut.onActivated: postDialogRepeater.open(
                                            "", "", "", "", "", "",
                                            "", "", "", "", "", []
                                            )
        searchDialogShortcut.onActivated: searchDialog.open()
        addColumnDialogShortcut.onActivated: addColumnDialog.open()
        onShowLeftColumn: scrollView.showLeft()
        onShowRightColumn: scrollView.showRight()
        onShowColumn: (index) => {
            if(index === -1){
                //一番右
                scrollView.showRightMost()
            }else if(index === 1){
                scrollView.showLeftMost()
            }else if(index > 1 && index <= 9){
                scrollView.showColumn(index-1)
            }
        }
    }

    SettingDialog {
        id: settingDialog
        x: parent.width / 2 - width / 2
        y: sideBarItem.height / 2 - height / 2
        onAccepted: {
            repeater.updateSettings(2)
            translatorChanger.triggered(settingDialog.settings.language)
        }
    }

    ScheduledPostListDialog {
        id: scheduledPostListDialog
        accountModel: accountListModel
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    SearchDialog {
        id: searchDialog
        accountModel: accountListModel
        onAccepted: {
            console.log("selectedAccountIndex=" + selectedAccountIndex + ", searchType=" + searchType)
            var component_type = 2
            var column_name = qsTr("Search posts")
            if(searchType === "users"){
                component_type = 3
                column_name = qsTr("Search users")
            }
            columnManageModel.append(accountListModel.item(selectedAccountIndex, AccountListModel.UuidRole),
                                     component_type, false, 300000, 400,
                                     settingDialog.settings.imageLayoutType, column_name, searchDialog.searchText, [])
            scrollView.showRightMost()
        }
    }

    AddColumnDialog {
        id: addColumnDialog
        accountModel: accountListModel
        onAccepted: {
            console.log("Add column\n  selectedAccountIndex=" + selectedAccountIndex +
                        "\n  selectedType=" + selectedType +
                        "\n  selectedName=" + selectedName +
                        "\n  selectedUri=" + selectedUri)
            columnManageModel.append(accountListModel.item(selectedAccountIndex, AccountListModel.UuidRole),
                                     selectedType, false, 300000, 500,
                                     settingDialog.settings.imageLayoutType, selectedName, selectedUri, [],
                                     selectedType === 9 ? selectedRuleId : "")
            scrollView.showRightMost()
        }
        onOpenSatisticsAndLogs: (account_uuid) => {
            console.log("onOpenSatisticsAndLogs:" + account_uuid)
            if(logViewDialog.minimized) {
                logViewDialog.open()
                addColumnDialog.reject()
            }else if(logViewDialog.account.set(accountListModel, account_uuid)){
                logViewDialog.open()
                addColumnDialog.reject()
            }
        }
        onOpenDiscoverFeeds: (account_uuid) => {
            console.log("onOpenDiscoverFeeds:" + account_uuid)
            if(discoverFeedsDialog.account.set(accountListModel, account_uuid)){
                discoverFeedsDialog.open()
                addColumnDialog.reject()
            }
        }
        onOpenRealtimeFeedEditor: (account_uuid, rule_id, display_name, condition) => {
            console.log("onOpenRealtimeFeedEditor:" + account_uuid
                        + ", rule_id:" + rule_id
                        + ", display_name:" + display_name
                        + ", condition:" + condition)
            if(realtimeFeedEditorDialog.account.set(accountListModel, account_uuid)){
                realtimeFeedEditorDialog.setupAndOpen(rule_id, display_name, condition)
            }
        }
        onRequestRemoveRealtimeFeedRule: (account_uuid, rule_id, display_name) => {
            var keys = columnManageModel.keysOfRealtimeFeedRule(account_uuid, rule_id)
            removeRealtimeFeedRuleDialog.accountUuid = account_uuid
            removeRealtimeFeedRuleDialog.ruleId = rule_id
            removeRealtimeFeedRuleDialog.columnKeys = keys
            var message = qsTr("Delete the rule \"%1\"?").arg(display_name)
            if(keys.length > 0){
                message += "\n" + qsTr("The columns using this rule will also be deleted. (%1 columns)").arg(keys.length)
            }
            removeRealtimeFeedRuleDialog.show("normal", qsTr("Delete rule"), message)
        }

        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }

    AccountDialog {
        id: accountDialog
        property bool showLogainAgainMessage: false
        accountModel: accountListModel
        onOpened: {
            if(showLogainAgainMessage){
                errorNotificationManager.notify(qsTr("Authentication error"),
                                                 qsTr("Some accounts require you to log in again."))
            }
            showLogainAgainMessage = false
        }
        onClosed: {
            if(columnManageModel.rowCount() === 0){
                if(accountListModel.allAccountsReady){
                    // すべてのアカウント情報の認証が終わったのでカラムを復元
                    console.log("start loading columns")
                    columnManageModel.load()
                    listsListModel.load()
                }
            }else{
                accountListModel.syncColumn()
            }
        }
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
        onRequestAddMutedWords: (account_uuid) => {
            if(addMutedWordDialog.account.set(accountListModel, account_uuid)){
                addMutedWordDialog.open()
            }
        }
        onRequestStatisticsAndLogs: (account_uuid) => {
            if(logViewDialog.minimized) {
                logViewDialog.open()
                accountDialog.close()
            }else if(logViewDialog.account.set(accountListModel, account_uuid)){
                logViewDialog.open()
                accountDialog.close()
            }
        }
    }

    DiscoverFeedsDialog {
        id: discoverFeedsDialog
        onAccepted: {
            columnManageModel.append(discoverFeedsDialog.account.uuid,
                                     4, false, 300000, 500,
                                     settingDialog.settings.imageLayoutType, selectedName, selectedUri, [])
            scrollView.showRightMost()
        }
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }

    ColumnSettingDialog {
        id: columnsettingDialog

        function openWithKey(key) {
            columnKey = key
            var i = columnManageModel.indexOf(columnKey)
            console.log("open column setting dialog:" + i + ", " + columnKey)
            if(i >= 0){
                // 言語を切り替えたときに選択項目を変更しないと初期表示の言語が変わらないのでいったん変更
                autoLoadingIntervalCombo.currentIndex = -1
                imageLayoutCombobox.currentIndex = -1

                autoLoadingCheckbox.checked = columnManageModel.item(i, ColumnListModel.AutoLoadingRole)
                autoLoadingIntervalCombo.setByValue(columnManageModel.item(i, ColumnListModel.LoadingIntervalRole))
                columnWidthSlider.value = columnManageModel.item(i, ColumnListModel.WidthRole)
                componentType = columnManageModel.item(i, ColumnListModel.ComponentTypeRole)
                imageLayoutCombobox.setByValue(columnManageModel.item(i, ColumnListModel.ImageLayoutTypeRole))

                visibleLikeCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleLikeRole)
                visibleRepostCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleRepostRole)
                visibleFollowCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleFollowRole)
                visibleMentionCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleMentionRole)
                visibleReplyCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleReplyRole)
                visibleQuoteCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleQuoteRole)
                visibleLikeViaRepostCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleLikeViaRepostRole)
                visibleRepostViaRepostCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleRepostViaRepostRole)
                visibleSubscribedPostCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleSubscribedPostRole)
                visibleReplyToUnfollowedUsersCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleReplyToUnfollowedUsersRole)
                visibleRepostOfOwnCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleRepostOfOwnRole)
                visibleRepostOfFollowingUsersCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleRepostOfFollowingUsersRole)
                visibleRepostOfUnfollowingUsersCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleRepostOfUnfollowingUsersRole)
                visibleRepostOfMineCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleRepostOfMineRole)
                visibleRepostByMeCheckBox.checked = columnManageModel.item(i, ColumnListModel.VisibleRepostByMeRole)

                aggregateReactionsCheckBox.checked = columnManageModel.item(i, ColumnListModel.AggregateReactionsRole)
                realtimeCheckBox.checked = columnManageModel.item(i, ColumnListModel.RealtimeRole)

                open()
            }
        }

        onAccepted: {
            var i = columnManageModel.indexOf(columnKey)
            if(i >= 0){
                columnManageModel.update(i, ColumnListModel.AutoLoadingRole, autoLoadingCheckbox.checked)
                columnManageModel.update(i, ColumnListModel.LoadingIntervalRole, autoLoadingIntervalCombo.currentValue)
                columnManageModel.update(i, ColumnListModel.WidthRole, columnWidthSlider.value)
                columnManageModel.update(i, ColumnListModel.ImageLayoutTypeRole, imageLayoutCombobox.currentValue)

                columnManageModel.update(i, ColumnListModel.VisibleLikeRole, visibleLikeCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleRepostRole, visibleRepostCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleFollowRole, visibleFollowCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleMentionRole, visibleMentionCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleReplyRole, visibleReplyCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleQuoteRole, visibleQuoteCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleLikeViaRepostRole, visibleLikeViaRepostCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleRepostViaRepostRole, visibleRepostViaRepostCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleSubscribedPostRole, visibleSubscribedPostCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleReplyToUnfollowedUsersRole, visibleReplyToUnfollowedUsersCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleRepostOfOwnRole, visibleRepostOfOwnCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleRepostOfFollowingUsersRole, visibleRepostOfFollowingUsersCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleRepostOfUnfollowingUsersRole, visibleRepostOfUnfollowingUsersCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleRepostOfMineRole, visibleRepostOfMineCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.VisibleRepostByMeRole, visibleRepostByMeCheckBox.checked)

                columnManageModel.update(i, ColumnListModel.AggregateReactionsRole, aggregateReactionsCheckBox.checked)
                columnManageModel.update(i, ColumnListModel.RealtimeRole, realtimeCheckBox.checked)

                repeater.updateSettings(0)
            }
        }
    }

    ReportPostDialog {
        id: reportDialog
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    ReportAccountDialog {
        id: reportAccountDialog
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    ReportMessageDialog {
        id: reportMessageDialog
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    AddToListDialog {
        id: addToListDialog
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    AddListDialog {
        id: addListDialog
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    EditProfileDialog {
        id: editProfileDialog
        property var callback
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
        onAccepted: accountListModel.refreshAccountProfile(editProfileDialog.account.uuid)
        onUpdatedProfile: (did, avatar, banner, display_name, description, pronouns, website, links) => {
            if(editProfileDialog.callback){
                editProfileDialog.callback(did, avatar, banner, display_name, description, pronouns, website, links)
            }
        }

    }
    EditPostDialog {
        id: editPostDialog
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    UpdateActivitySubscriptionDialog {
        id: updateActivitySubscriptionDialog
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }
    AddMutedWordDialog {
        id: addMutedWordDialog
    }
    SelectThreadGateDialog {
        id: selectThreadGateDialog
        property string postUri: ""
        property string threadgateUri: ""
        property var callback
        property string updateSequence: "" // threadgate, postgate
        onOpened: {
            selectThreadGateDialog.ready = false
            recordOperator.setAccount(selectThreadGateDialog.account.uuid)
            recordOperator.clear()
            recordOperator.requestPostGate(postUri)
        }
        onAccepted: {
            console.log("Update threadgate\n  uri=" + postUri + "\n  tg_uri=" + threadgateUri +
                        "\n  type=" + selectedType + "\n  options=" + selectedOptions +
                        "\n  quoteEnabled=" + selectedQuoteEnabled)
            console.log("\n  initialType=" + initialType + "\n  initialOptions=" + initialOptions +
                        "\n  initialQuoteEnabled=" + initialQuoteEnabled)
            var no_change_threadgate=false
            var no_change_postgate=(initialQuoteEnabled === selectedQuoteEnabled)
            if(initialOptions.length === selectedOptions.length){
                no_change_threadgate=true
                for(var i=0; i<initialOptions.length; i++){
                    if(initialOptions[i] !== selectedOptions[i]){
                        no_change_threadgate=false
                        break
                    }
                }
                no_change_threadgate = (no_change_threadgate && initialType === selectedType)
            }
            if(no_change_threadgate && no_change_postgate){
                console.log("No change threadgate and postgate.")
                updateSequence = ""
            }else if(no_change_threadgate){
                console.log("No change threadgate.")
                updateSequence = "postgate"
            }else if(no_change_postgate){
                console.log("No change postgate.")
                updateSequence = "threadgate"
            }else{
                updateSequence = "threadgate"
            }

            recordOperator.setAccount(selectThreadGateDialog.account.uuid)
            recordOperator.clear()
            if(updateSequence === "threadgate"){
                console.log("Update threadgate")
                recordOperator.updateThreadGate(postUri,
                                                threadgateUri,
                                                selectedType,
                                                selectedOptions)
                operationProgressManager.notify("threadgate", "progress", qsTr("Updating 'Edit interaction settings' ..."), "")
            }else if(updateSequence === "postgate"){
                console.log("Update postgate")
                recordOperator.updateQuoteEnabled(postUri,
                                                  selectedQuoteEnabled)
                operationProgressManager.notify("threadgate", "progress", qsTr("Updating 'Edit interaction settings' ..."), "")
            }
        }
        Connections {
            target: recordOperator
            function onFinished(success, uri, cid) {
                if(success && selectThreadGateDialog.postUri.length > 0){
                    if(selectThreadGateDialog.updateSequence === "threadgate"
                            && (selectThreadGateDialog.initialQuoteEnabled !== selectThreadGateDialog.selectedQuoteEnabled)){
                        console.log("Update postgate")
                        selectThreadGateDialog.updateSequence = "postgate"
                        recordOperator.updateQuoteEnabled(selectThreadGateDialog.postUri,
                                                          selectThreadGateDialog.selectedQuoteEnabled)
                    }else{
                        operationProgressManager.clear("threadgate", "progress")
                        selectThreadGateDialog.postUri = ""
                        selectThreadGateDialog.threadgateUri = ""
                        selectThreadGateDialog.updateSequence = ""
                        if(selectThreadGateDialog.callback){
                            selectThreadGateDialog.callback(uri, selectThreadGateDialog.selectedType, selectThreadGateDialog.selectedOptions)
                        }
                        selectThreadGateDialog.clear()
                    }
                }
            }
            function onFinishedRequestPostGate(success, quote_enabled, uris){
                console.log("Get init quote enabled:" + quote_enabled + ", " + success)
                selectThreadGateDialog.initialQuoteEnabled = quote_enabled
                selectThreadGateDialog.ready = true
            }
        }
    }
    LogViewDialog {
        id: logViewDialog
        parentHeight: parent.height
        onErrorOccurred: (uuid, code, message) => appWindow.errorHandler(uuid, code, message)
        onRequestNotifyProgress: (itemId, contentId, headerText, message) => operationProgressManager.notify(itemId, contentId, headerText, message)
        onRequestClearProgress: (itemId, contentId) => operationProgressManager.clear(itemId, contentId)

        onRequestReply: (account_uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) => {
            console.log(account_uuid + ",\n" +
                        cid + ", "+ uri + ",\n" +
                        reply_root_cid + ", "+ reply_root_uri + ",\n" +
                        avatar + ",\n" +
                        display_name + ", "+ handle + ", "+ indexed_at + ",\n"+ text)
            postDialogRepeater.open(
                "reply", account_uuid, cid, uri, reply_root_cid, reply_root_uri,
                avatar, display_name, handle, indexed_at, text, []
                )
        }
        onRequestQuote: (account_uuid, cid, uri, avatar, display_name, handle, indexed_at, text) => {
            postDialogRepeater.open(
                "quote", account_uuid, cid, uri, "", "",
                avatar, display_name, handle, indexed_at, text, []
                )
        }
        // ダイアログより前に出せない
        // onRequestViewImages: (index, paths, alts) => imageFullView.open(index, paths, alts)
        onRequestAddMutedWord: (account_uuid, text) => {
            console.log(account_uuid + ", " + text)
            if(addMutedWordDialog.account.set(accountListModel, account_uuid)){
                addMutedWordDialog.initialValue = text
                addMutedWordDialog.open()
            }
        }
        onRequestEditPost: (account_uuid, source, callback) => appWindow.editPost(account_uuid, source, callback)
        onRequestUpdateThreadGate: (account_uuid, uri, threadgate_uri, type, rules, callback) => {
            if(selectThreadGateDialog.account.set(accountListModel, account_uuid)){
                selectThreadGateDialog.postUri = uri
                selectThreadGateDialog.threadgateUri = threadgate_uri
                selectThreadGateDialog.initialQuoteEnabled = true
                selectThreadGateDialog.initialType = type
                selectThreadGateDialog.initialOptions = rules
                selectThreadGateDialog.callback = callback
                selectThreadGateDialog.open()
            }
        }
        onHoveredLinkChanged: hoveredLinkFrame.text = hoveredLink
    }
    RealtimeFeedEditorDialog {
        id: realtimeFeedEditorDialog
        onSaved: (account_uuid, rule_id, name, condition) => {
            // ルールを使っているカラムに反映する
            if(columnManageModel.updateRealtimeFeedRule(account_uuid, rule_id, name, condition) > 0){
                repeater.updateSettings(0)
            }
        }
        onAccepted: addColumnDialog.reloadRealtimeFeedRules()
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
    }

    MessageDialog {
        id: messageDialog
    }

    MessageDialog {
        id: scheduledAuthorizationDialog
        useCancel: true
        acceptButtonText: qsTr("Open Chronosky")
        rejectButtonText: qsTr("Close")
        property string authorizationUrl: ""
        onAccepted: Qt.openUrlExternally(authorizationUrl)
    }

    MessageDialog {
        id: removeRealtimeFeedRuleDialog
        useCancel: true
        acceptButtonText: qsTr("Delete")
        property string accountUuid: ""
        property string ruleId: ""
        property var columnKeys: []
        onAccepted: {
            addColumnDialog.removeRealtimeFeedRule(accountUuid, ruleId)
            for(var i=0; i<columnKeys.length; i++){
                console.log("remove column:" + columnKeys[i])
                columnManageModel.removeByKey(columnKeys[i])
            }
            if(columnKeys.length > 0){
                repeater.updateSettings(1)
            }
        }
    }

    // アカウントの管理
    // カラムとこのモデルとの紐付けはインデックスで実施する
    // アカウント管理で内容が変更されたときにカラムとインデックスの関係が崩れるのでuuidで確認する
    AccountListModel {
        id: accountListModel
        onFinished: {
            console.log("onFinished:" + allAccountsReady + ", count=" + columnManageModel.rowCount())
            operationProgressManager.clear("accounts", "progress")
            if(accountDialog.visible === true){
                // ダイアログが開いているときはアカウント追加のたびに呼ばれるので何もしない
            }else if(rowCount() === 0){
                accountDialog.open()
            }else if(columnManageModel.rowCount() === 0){
                if(allAccountsReady){
                    // すべてのアカウント情報の認証が終わったのでカラムを復元
                    console.log("start loading columns")
                    columnManageModel.load()
                    listsListModel.load()
                }else{
                    // 失敗しているアカウントがあるのでダイアログを出す
                    messageDialog.close()
                    accountDialog.showLogainAgainMessage = true
                    accountDialog.open()
                }
            }
        }

        onErrorOccurred: (code, message) => appWindow.errorHandler("", code, message)

        function syncColumn(){
            // アカウント一覧にないものを消す
            var exist = false
            for(var i=columnManageModel.rowCount()-1; i>=0; i--){
                exist = false
                for(var a=0; a<accountListModel.rowCount();a++){
                    if(columnManageModel.item(i, ColumnListModel.AccountUuidRole) === accountListModel.item(a, AccountListModel.UuidRole)){
                        exist = true
                    }
                }
                if(exist === false){
                    columnManageModel.remove(i)
                }
            }
        }
    }
    ListsListModel {
        // リストのキャッシュ用
        id: listsListModel
        visibilityType: ListsListModel.VisibilityTypeCuration

        property int currentAccountIndex: -1
        function load(next){
            if(!next){
                currentAccountIndex = accountListModel.count - 1
            }
            if(currentAccountIndex < 0){
                operationProgressManager.clear("lists", "progress")
                return
            }
            var row = accountListModel.count - currentAccountIndex - 1
            if(row < 0){
                operationProgressManager.clear("lists", "progress")
                return
            }
            var handle = accountListModel.item(currentAccountIndex, AccountListModel.HandleRole)
            if(!accountListModel.item(currentAccountIndex, AccountListModel.AuthorizedRole)){
                console.log("Not authorized. load next.")
                currentAccountIndex -= 1
                load(true)
            }else{
                setAccount(accountListModel.item(currentAccountIndex, AccountListModel.UuidRole))
                actor = did
                searchTarget = "#cache"
                if(listsListModel.getLatest()){
                    operationProgressManager.notify("lists", "progress",
                            qsTr("Loading lists") + " (" + handle + ") ... " + (row+1) + "/" + accountListModel.count, "")
                }else{
                    operationProgressManager.clear("lists", "progress")
                }
            }
        }

        onRunningChanged: {
            console.log("listsListModel:" + listsListModel.running)
            if(running){
                return
            }
            currentAccountIndex -= 1
            load(true)
        }
    }

    Component {
        id: columnView
        ColumnView {
            onRequestReply: (account_uuid, cid, uri, reply_root_cid, reply_root_uri, avatar, display_name, handle, indexed_at, text) => {
                console.log(account_uuid + ",\n" +
                            cid + ", "+ uri + ",\n" +
                            reply_root_cid + ", "+ reply_root_uri + ",\n" +
                            avatar + ",\n" +
                            display_name + ", "+ handle + ", "+ indexed_at + ",\n"+ text)
                postDialogRepeater.open(
                    "reply", account_uuid, cid, uri, reply_root_cid, reply_root_uri,
                    avatar, display_name, handle, indexed_at, text, []
                    )
            }
            onRequestQuote: (account_uuid, cid, uri, avatar, display_name, handle, indexed_at, text) => {
                postDialogRepeater.open(
                    "quote", account_uuid, cid, uri, "", "",
                    avatar, display_name, handle, indexed_at, text, []
                    )
            }
            onRequestMention: (account_uuid, handle) => {
                postDialogRepeater.open(
                    "normal", account_uuid, "", "", "", "",
                    "", "", handle, "", "", []
                    )
            }
            onRequestMessage: (account_uuid, did, current_column_key) => {
                var pos = columnManageModel.insertNext(current_column_key, account_uuid, 8, false, 300000, 350,
                                                       settingDialog.settings.imageLayoutType,
                                                       qsTr("Chat"), "", [did])
                repeater.updateSettings(1)
                scrollView.showColumn(pos)
            }

            onRequestViewAuthorFeed: (account_uuid, did, handle) => {
                columnManageModel.append(account_uuid, 5, false, 300000, 400,
                                         settingDialog.settings.imageLayoutType, handle, did, [])
                scrollView.showRightMost()
            }
            onRequestViewImages: (index, paths, alts) => imageFullView.open(index, paths, alts)
            onRequestViewFeedGenerator: (account_uuid, name, uri) => {
                columnManageModel.append(account_uuid, 4, false, 300000, 500,
                                         settingDialog.settings.imageLayoutType, name, uri, [])
                scrollView.showRightMost()
            }
            onRequestViewSearchPosts: (account_uuid, text, current_column_key) => {
                console.log("Search:" + account_uuid + ", " + text + ", " + current_column_key)
                var pos = columnManageModel.insertNext(current_column_key, account_uuid, 2, false, 300000, 350,
                                                       settingDialog.settings.imageLayoutType,
                                                       qsTr("Search posts"), text, [])
                repeater.updateSettings(1)
                scrollView.showColumn(pos)
            }
            onRequestViewListFeed: (account_uuid, uri, name) => {
                console.log("uuid=" + account_uuid + "\nuri=" + uri + "\nname=" + name)
                columnManageModel.append(account_uuid, 6, false, 300000, 500,
                                         settingDialog.settings.imageLayoutType, name, uri, [])
                scrollView.showRightMost()
            }

            onRequestReportPost: (account_uuid, uri, cid) => {
                if(reportDialog.account.set(accountListModel, account_uuid)){
                    reportDialog.targetUri = uri
                    reportDialog.targetCid = cid
                    reportDialog.open()
                }
            }
            onRequestReportAccount: (account_uuid, did) => {
                if(reportAccountDialog.account.set(accountListModel, account_uuid)){
                    reportAccountDialog.targetDid = did
                    reportAccountDialog.open()
                }
            }
            onRequestReportMessage: (account_uuid, did, convo_id, message_id) => {
                if(reportMessageDialog.account.set(accountListModel, account_uuid)){
                    console.log("onRequestReportMessage: account_uuid=" + account_uuid + ", did=" + did + ", convo_id=" + convo_id + ", message_id=" + message_id)
                    reportMessageDialog.targetAccountDid = did
                    reportMessageDialog.targetConvoId = convo_id
                    reportMessageDialog.targetMessageId = message_id
                    reportMessageDialog.open()
                }
            }

            onRequestAddRemoveFromLists: (account_uuid, did) => {
                if(addToListDialog.account.set(accountListModel, account_uuid)){
                    addToListDialog.targetDid = did
                    addToListDialog.open()
                }
            }
            onRequestAddMutedWord: (account_uuid, text) => {
                console.log(account_uuid + ", " + text)
                if(addMutedWordDialog.account.set(accountListModel, account_uuid)){
                    addMutedWordDialog.initialValue = text
                    addMutedWordDialog.open()
                }
            }

            onRequestEditProfile: (account_uuid, did, avatar, banner, display_name, description
                                   , pronouns, website, links, callback) => {
                if(editProfileDialog.account.set(accountListModel, account_uuid)){
                    editProfileDialog.avatar = avatar
                    editProfileDialog.banner = banner
                    editProfileDialog.displayName = display_name
                    editProfileDialog.description = description
                    editProfileDialog.pronouns = pronouns
                    editProfileDialog.website = website
                    editProfileDialog.links = links
                    editProfileDialog.callback = callback
                    editProfileDialog.open()
                }
            }
            onRequestEditList: (account_uuid, uri, avatar, name, description) => {
                if(addListDialog.account.set(accountListModel, account_uuid)){
                    addListDialog.editMode = true
                    addListDialog.listUri = uri
                    addListDialog.avatar = avatar
                    addListDialog.displayName = name
                    addListDialog.description = description
                    addListDialog.open()
                }
            }
            onRequestViewDocument: (account_uuid, uri, link_url, current_column_key) =>
                                   standardDocumentDialog.openDocument(account_uuid, uri, current_column_key, link_url)
            onRequestSubscribeToPosts: (account_uuid, did, post, reply) => {
                console.log("onRequestSubscribeToPosts:" + account_uuid
                            + ", did:" + did + ", post:" + post + ", reply:" + reply)
                if(updateActivitySubscriptionDialog.account.set(accountListModel, account_uuid)){
                    updateActivitySubscriptionDialog.targetDid = did
                    updateActivitySubscriptionDialog.defaultPost = post
                    updateActivitySubscriptionDialog.defaultReply = reply
                    updateActivitySubscriptionDialog.open()
                }
            }
            onRequestEditPost: (account_uuid, source, callback) => appWindow.editPost(account_uuid, source, callback)
            onRequestUpdateThreadGate: (account_uuid, uri, threadgate_uri, type, rules, callback) => {
                if(selectThreadGateDialog.account.set(accountListModel, account_uuid)){
                    selectThreadGateDialog.postUri = uri
                    selectThreadGateDialog.threadgateUri = threadgate_uri
                    selectThreadGateDialog.initialType = type
                    selectThreadGateDialog.initialOptions = rules
                    selectThreadGateDialog.callback = callback
                    selectThreadGateDialog.open()
                }
            }

            onRequestMoveToLeft: (key) => {
                console.log("move to left:" + key)
                columnManageModel.move(key, ColumnListModel.MoveLeft)
                repeater.updateSettings(1)
            }
            onRequestMoveToRight: (key) => {
                console.log("move to right:" + key)
                columnManageModel.move(key, ColumnListModel.MoveRight)
                repeater.updateSettings(1)
            }
            onRequestDragStarted: (key) => scrollView.beginColumnDrag(key)
            onRequestSuppressScroll: (suppress) => scrollView.suppressScroll(suppress)
            onRequestDragMoved: (key, scene_pos) => scrollView.updateColumnDrag(key, scene_pos)
            onRequestDragFinished: (key, scene_pos, canceled) => {
                if(canceled){
                    scrollView.cancelColumnDrag()
                }else{
                    scrollView.endColumnDrag(key, scene_pos)
                }
            }
            onRequestRemove: (key) => {
                console.log("remove column:" + key)
                columnManageModel.removeByKey(key)
                repeater.updateSettings(1)
            }
            onRequestDisplayOfColumnSetting: (key) => columnsettingDialog.openWithKey(key)
            onHoveredLinkChanged: hoveredLinkFrame.text = hoveredLink
            onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
        }
    }

    VersionInfomation {
        anchors.right: rootLayout.right
        anchors.bottom: rootLayout.bottom
        anchors.rightMargin: 5
        anchors.bottomMargin: scrollView.ScrollBar.horizontal.height + 5
        visible: ((scrollView.contentWidth + sideBarItem.width) < x) && settingDialog.settings.displayVersionInfoInMainArea
    }

    RowLayout {
        id: rootLayout
        anchors.fill: parent
        spacing: 0
        Item {
            id: sideBarItem
            Layout.fillHeight: true
            Layout.minimumWidth: 48
            Layout.preferredWidth: AdjustedValues.v48
            Layout.maximumWidth: AdjustedValues.v96
            SideBar {
                anchors.fill: parent
                anchors.margins: 1
                ready: accountListModel.allAccountsReady
                post.onClicked: postDialogRepeater.open(
                                    "", "", "", "", "", "",
                                    "", "", "", "", "", []
                                    )
                search.onClicked: searchDialog.open()
                scheduledPosts.onClicked: scheduledPostListDialog.open()
                addColumn.onClicked: addColumnDialog.open()
                moderation.onClicked: console.log("click moderation")
                account.onClicked: accountDialog.open()
                setting.onClicked: settingDialog.open()
            }
        }
        Rectangle {
            Layout.preferredWidth: 3
            Layout.fillHeight: true
            color: Material.dividerColor
        }
        ScrollView {
            id: scrollView
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 2
            ScrollBar.vertical.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical.interactive: false
            ScrollBar.vertical.snapMode: ScrollBar.SnapAlways
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOn
            clip: true

            property int prevShowPosition: 0
            property int rows: settingDialog.settings.rowCount
            property int childHeight: scrollView.height - scrollView.ScrollBar.horizontal.height
            contentHeight: childHeight

            function showLeftMost() {
                showColumn(0)
            }

            function showRightMost() {
                // scrollView.contentItemはFlickable
                // Flickableの幅が全カラムの幅より小さくなったら移動させる
                showColumn(repeater.count - 1)
            }

            function showLeft() {
                showColumn(columnManageModel.moveSelectionToLeft())
            }

            function showRight() {
                showColumn(columnManageModel.moveSelectionToRight())
            }

            function showColumn(position){
                var row_list = columnManageModel.getRowListInOrderOfPosition()
                var item = undefined
                if(row_list.length <= position){
                    return
                }
                var direction = "left"
                if(prevShowPosition < position){
                    direction = "right"
                }
                prevShowPosition = position

                item = repeater.itemAt(row_list[position])   //ここのitemはloader自身
                if(item){
                    if((item.x + item.width) > scrollView.contentItem.width && direction === "right"){
                        scrollView.contentItem.contentX = (item.x + item.width) - scrollView.contentItem.width
                    }else if(item.x < scrollView.contentItem.contentX){
                        scrollView.contentItem.contentX = item.x
                    }
                    columnCursor.width = item.width
                    columnCursor.height = item.height
                    columnCursor.x = item.x
                    columnCursor.y = item.y
                    columnCursorAnimation.stop()
                    columnCursorAnimation.start()
                    // 選択位置の更新
                    columnManageModel.moveSelection(position)
                    repeater.updateSelection()
                }
            }

            // ---- カラムのドラッグによる並べ替え ----
            property string dragKey: ""         // ドラッグ中のカラムのキー（空ならドラッグしていない）
            property int dragFromPosition: -1   // ドラッグ中のカラムの元の位置
            property int dragInsertPosition: -1 // 挿入する位置（0〜カラム数）
            property point dragScenePos: Qt.point(0, 0)
            property bool dragPrevInteractive: true
            property bool scrollSuppressed: false
            property bool suppressPrevInteractive: true

            // カラムに重なったポップアップを操作している間、スクロールで操作を奪わないようにする
            function suppressScroll(suppress) {
                if(suppress === scrollSuppressed){
                    return
                }
                scrollSuppressed = suppress
                if(suppress){
                    suppressPrevInteractive = scrollView.contentItem.interactive
                    scrollView.contentItem.interactive = false
                }else{
                    scrollView.contentItem.interactive = suppressPrevInteractive
                }
            }

            function beginColumnDrag(key) {
                var row = columnManageModel.indexOf(key)
                var item = repeater.itemAt(row)   //ここのitemはloader自身
                if(row < 0 || !item){
                    return
                }
                dragKey = key
                dragFromPosition = columnManageModel.getPosition(row)
                dragInsertPosition = -1
                dragPrevInteractive = scrollView.contentItem.interactive
                scrollView.contentItem.interactive = false

                columnDragSource.x = item.x
                columnDragSource.y = item.y
                columnDragSource.width = item.width
                columnDragSource.height = item.height
                columnDragGhost.title = item.item ? item.item.headerTitle : ""
                columnDragGhost.subTitle = item.item ? ("@" + item.item.account.handle) : ""
            }

            function updateColumnDrag(key, scene_pos) {
                if(dragKey === "" || dragKey !== key){
                    return
                }
                dragScenePos = scene_pos
                var p = columnDragGhost.parent.mapFromItem(null, scene_pos.x, scene_pos.y)
                columnDragGhost.x = p.x + 12
                columnDragGhost.y = p.y + 12
                updateColumnDragInsertPosition()
            }

            function endColumnDrag(key, scene_pos) {
                if(dragKey === "" || dragKey !== key){
                    return
                }
                dragScenePos = scene_pos
                updateColumnDragInsertPosition()
                var insert_pos = dragInsertPosition
                var from_pos = dragFromPosition
                finishColumnDrag()

                if(insert_pos < 0){
                    return
                }
                var to_pos = (insert_pos > from_pos) ? (insert_pos - 1) : insert_pos
                if(to_pos === from_pos){
                    return
                }
                console.log("move column:" + key + ", " + from_pos + " -> " + to_pos)
                columnManageModel.moveToPosition(key, to_pos)
                repeater.updateSettings(1)
                showColumn(to_pos)
            }

            function cancelColumnDrag() {
                if(dragKey === ""){
                    return
                }
                console.log("cancel column drag:" + dragKey)
                finishColumnDrag()
            }

            function finishColumnDrag() {
                dragKey = ""
                dragFromPosition = -1
                dragInsertPosition = -1
                scrollView.contentItem.interactive = dragPrevInteractive
            }

            // ドラッグ中の位置から挿入位置を求めて、挿入マーカーを更新する
            function updateColumnDragInsertPosition() {
                var p = repeater.parent.mapFromItem(null, dragScenePos.x, dragScenePos.y)   // Flickableのコンテンツ座標
                var row_list = columnManageModel.getRowListInOrderOfPosition()
                var found = false
                var insert_pos = -1
                var marker_x = 0
                var marker_y = 0
                var marker_h = 0
                for(var pos=0; pos<row_list.length; pos++){
                    var item = repeater.itemAt(row_list[pos])   //ここのitemはloader自身
                    if(!item || p.y < item.y || p.y >= (item.y + item.height)){
                        continue
                    }
                    marker_y = item.y
                    marker_h = item.height
                    if(p.x < (item.x + item.width / 2)){
                        // カラムの左半分なら、そのカラムの前に挿入
                        insert_pos = pos
                        marker_x = item.x - 3
                        found = true
                        break
                    }
                    // 行の最後のカラムより右側にいる場合に備えて覚えておく
                    insert_pos = pos + 1
                    marker_x = item.x + item.width
                }
                if(insert_pos < 0){
                    // どの行にも当たらないときは直前の状態を維持する
                    return
                }
                dragInsertPosition = insert_pos
                columnDragMarker.x = Math.max(0, marker_x)
                columnDragMarker.y = marker_y
                columnDragMarker.height = marker_h
            }

            Timer {
                // ドラッグ中に端に近づいたら自動でスクロールする
                interval: 30
                repeat: true
                running: scrollView.dragKey !== ""
                onTriggered: {
                    var flickable = scrollView.contentItem
                    var p = flickable.mapFromItem(null, scrollView.dragScenePos.x, scrollView.dragScenePos.y)
                    var edge = 40 * AdjustedValues.ratio
                    var step = 0
                    if(p.x < edge){
                        step = -Math.ceil((edge - p.x) / 2)
                    }else if(p.x > (flickable.width - edge)){
                        step = Math.ceil((p.x - (flickable.width - edge)) / 2)
                    }
                    if(step === 0){
                        return
                    }
                    var max_x = Math.max(0, flickable.contentWidth - flickable.width)
                    var x = Math.min(max_x, Math.max(0, flickable.contentX + step))
                    if(x !== flickable.contentX){
                        flickable.contentX = x
                        scrollView.updateColumnDragInsertPosition()
                    }
                }
            }

            Shortcut {
                enabled: scrollView.dragKey !== ""
                context: Qt.ApplicationShortcut
                sequence: "Esc"
                onActivated: scrollView.cancelColumnDrag()
            }

            Repeater {
                id: repeater
                model: ColumnListModel {
                    //カラムの情報管理
                    id: columnManageModel
                    onPositionChanged: repeater.updateSettings(1)
                }

                function updateSetting() {
                    for(var i=0; i<repeater.count; i++){
                        var item = repeater.itemAt(i)   //ここのitemはloader自身
                        item.setSettings()
                    }
                    updateContentWidth()
                }

                function updateSelection() {
                    for(var i=0; i<repeater.count; i++){
                        var item = repeater.itemAt(i)   //ここのitemはloader自身
                        item.updateSelection()
                    }
                }

                // target
                //  0:setting only
                //  1:layout only
                //  2:both
                function updateSettings(target) {
                    // モデルの順番を入れ替えるとLoader側が対応できないのと
                    // 最左にくるものから処理しないとレイアウトが循環して矛盾するため
                    // カラムの管理順ではなくポジションの順番で処理する
                    var row_list = columnManageModel.getRowListInOrderOfPosition()
                    for(var i=0; i<row_list.length; i++){
                        var item = repeater.itemAt(row_list[i])   //ここのitemはloader自身
                        if(target === 0){
                            item.setSettings()
                        }else if(target === 1){
                            item.setLayout()
                            item.updateSelection()
                        }else{
                            item.setSettings()
                            item.setLayout()
                            item.updateSelection()
                        }
                    }
                    updateContentWidth()
                }

                function updateContentWidth() {
                    var w = []
                    var prev_row = -1
                    var row_list = columnManageModel.getRowListInOrderOfPosition()
                    for(var i=0; i<row_list.length; i++){
                        var item = repeater.itemAt(row_list[i])   //ここのitemはloader自身
                        if(prev_row !== item.row){
                            w[item.row] = 0
                            prev_row = item.row
                        }
                        w[item.row] += item.width + item.anchors.leftMargin
                    }
                    var max_w = 0
                    for(i=0; i<w.length; i++){
                        max_w = (max_w < w[i]) ? w[i] : max_w
                    }
                    scrollView.contentWidth = max_w
                }

                Loader {
                    id: loader
                    y: {
                        // row * height
                        if(scrollView.rows === 1){
                            return 0
                        }else if(scrollView.rows === 2){
                            return row * scrollView.childHeight * settingDialog.settings.rowHeightRatio2 / 100
                        }else{
                            if(row === 0){
                                return 0
                            }else if(row === 1){
                                return scrollView.childHeight * settingDialog.settings.rowHeightRatio31 / 100
                            }else{
                                return scrollView.childHeight * settingDialog.settings.rowHeightRatio32 / 100
                            }
                        }
                    }
                    height: {
                        // scrollView.childHeight / scrollView.rows
                        if(scrollView.rows === 1){
                            return scrollView.childHeight
                        }else if(scrollView.rows === 2){
                            if(row === 0){
                                return scrollView.childHeight * settingDialog.settings.rowHeightRatio2 / 100
                            }else{
                                return scrollView.childHeight * (100 - settingDialog.settings.rowHeightRatio2) / 100
                            }
                        }else{
                            if(row === 0){
                                return scrollView.childHeight * settingDialog.settings.rowHeightRatio31 / 100
                            }else if(row === 1){
                                return scrollView.childHeight * (settingDialog.settings.rowHeightRatio32 - settingDialog.settings.rowHeightRatio31) / 100
                            }else{
                                return scrollView.childHeight * (100 - settingDialog.settings.rowHeightRatio32) / 100
                            }
                        }
                    }
                    property int row: 0
                    required property int index
                    required property string key
                    required property string accountUuid
                    required property int componentType
                    required property bool autoLoading
                    required property int loadingInterval
                    required property int column_width
                    required property int imageLayoutType
                    required property string name
                    required property string value
                    required property variant valueList
                    required property bool selected
                    required property bool visibleLike
                    required property bool visibleRepost
                    required property bool visibleFollow
                    required property bool visibleMention
                    required property bool visibleReply
                    required property bool visibleQuote
                    required property bool visibleLikeViaRepost
                    required property bool visibleRepostViaRepost
                    required property bool visibleSubscribedPost
                    required property bool visibleReplyToUnfollowedUsers
                    required property bool visibleRepostOfOwn
                    required property bool visibleRepostOfFollowingUsers
                    required property bool visibleRepostOfUnfollowingUsers
                    required property bool visibleRepostOfMine
                    required property bool visibleRepostByMe
                    required property bool aggregateReactions
                    required property bool realtime

                    width: column_width * AdjustedValues.ratio
                    sourceComponent: columnView

                    onLoaded: {
                        // Loaderで読み込んだComponentにアカウント情報など設定する
                        var row = accountListModel.indexAt(accountUuid)
                        console.log("(1) loader:" + row + ", " + accountUuid)
                        if(!item.account.set(accountListModel, accountUuid)){
                            return
                        }

                        item.columnKey = key
                        item.componentType = componentType
                        item.selected = selected
                        setSettings()
                        item.load()

                        if(index === columnManageModel.rowCount() - 1){
                            // 最後の時にレイアウトを設定する
                            // 読み込んでいる過程では左がいない場合がある
                            repeater.updateSettings(1)
                        }
                    }

                    function setLayout() {
                        var cur_pos = columnManageModel.getPosition(index)
                        var left_index = columnManageModel.getPreviousRow(index)
                        var count_in_row = Math.ceil(repeater.count / scrollView.rows)
                        var index_in_row = cur_pos % count_in_row
                        loader.row = Math.trunc(cur_pos / count_in_row)
                        console.log("setLayout(1)   :" + index + ": row=" + loader.row + ", index_in_row=" + index_in_row + ", count_in_row=" + count_in_row)
                        if(index_in_row === 0){
                            console.log("setLayout(2.1) :" + index + ": left_pos=" + left_index + ", left is " + loader.parent)
                            loader.anchors.left = loader.parent.left
                            loader.anchors.leftMargin = 0
                        }else if(left_index >= 0){
                            console.log("setLayout(2.2) :" + index + ": left_pos=" + left_index + ", left name=" + repeater.itemAt(left_index))//.item.settings.columnName)
                            loader.anchors.left = repeater.itemAt(left_index).right
                            loader.anchors.leftMargin = 3
                        }
                    }

                    function setSettings() {
                        item.settings.autoLoading = autoLoading
                        item.settings.loadingInterval = loadingInterval
                        item.settings.columnName = name
                        item.settings.columnValue = value
                        item.settings.columnValueList = valueList
                        item.settings.imageLayoutType = imageLayoutType

                        item.settings.visibleLike = visibleLike
                        item.settings.visibleRepost = visibleRepost
                        item.settings.visibleFollow = visibleFollow
                        item.settings.visibleMention = visibleMention
                        item.settings.visibleReply = visibleReply
                        item.settings.visibleQuote = visibleQuote
                        item.settings.visibleLikeViaRepost = visibleLikeViaRepost
                        item.settings.visibleRepostViaRepost = visibleRepostViaRepost
                        item.settings.visibleSubscribedPost = visibleSubscribedPost
                        item.settings.visibleReplyToUnfollowedUsers = visibleReplyToUnfollowedUsers
                        item.settings.visibleRepostOfOwn = visibleRepostOfOwn
                        item.settings.visibleRepostOfFollowingUsers = visibleRepostOfFollowingUsers
                        item.settings.visibleRepostOfUnfollowingUsers = visibleRepostOfUnfollowingUsers
                        item.settings.visibleRepostOfMine = visibleRepostOfMine
                        item.settings.visibleRepostByMe = visibleRepostByMe
                        item.settings.aggregateReactions = aggregateReactions
                        item.settings.realtime = realtime

                        item.settings.updateSeenNotification = settingDialog.settings.updateSeenNotification
                        item.settings.sequentialDisplayOfPosts = (settingDialog.settings.displayOfPosts === "sequential")
                        item.settings.enableNotificationsForReactionsOnReposts = settingDialog.settings.enableNotificationsForReactionsOnReposts
                        item.settings.autoHideDetailMode = settingDialog.settings.autoHideDetailMode
                    }

                    function updateSelection() {
                        item.selected = selected
                    }
                }
            }
            Rectangle {
                // ドラッグ中のカラム
                id: columnDragSource
                visible: scrollView.dragKey !== ""
                radius: 3
                color: Material.accentColor
                opacity: 0.15
            }
            Rectangle {
                // ドラッグ中の挿入位置
                id: columnDragMarker
                visible: scrollView.dragKey !== "" && scrollView.dragInsertPosition >= 0 &&
                         scrollView.dragInsertPosition !== scrollView.dragFromPosition &&
                         scrollView.dragInsertPosition !== (scrollView.dragFromPosition + 1)
                width: 3
                radius: 1
                color: Material.accentColor
            }
            Rectangle {
                id: columnCursor
                radius: 3
                color: "transparent"
                opacity: 0
                border.width: 1
                border.color: Material.color(Material.LightBlue)
                layer.enabled: true
                layer.effect: GlowC {
                    radius: 8
                    samples: 17
                    color: Material.color(Material.LightBlue)
                }

                NumberAnimation {
                    id: columnCursorAnimation
                    target: columnCursor
                    property: "opacity"
                    duration: 500
                    from: 1.0
                    to: 0.0
                    easing.type: Easing.Linear
                }
            }
        }
    }

    Frame {
        // ハイパーリンクの内容を表示する
        id: hoveredLinkFrame
        anchors.left: rootLayout.left
        anchors.bottom: rootLayout.bottom
        anchors.leftMargin: scrollView.x
        anchors.bottomMargin: scrollView.ScrollBar.horizontal.height + 5
        visible: hoveredLinkFrame.text.length > 0
        leftInset: 5
        rightInset: 5
        topInset: 2
        bottomInset: 2
        background: Rectangle {
            radius: 3
            color: Material.color(Material.BlueGrey)
        }
        property string text: ""

        Label {
            color: "white"
            font.pointSize: AdjustedValues.f10
            text: hoveredLinkFrame.text
        }
    }

    ColumnLayout {
        id: notificationLayout
        anchors.right: rootLayout.right
        anchors.bottom: rootLayout.bottom
        anchors.rightMargin: 5
        anchors.bottomMargin: scrollView.ScrollBar.horizontal.height + 5

        ErrorNotificationManager {
            id: errorNotificationManager
            Layout.alignment: Qt.AlignRight
            onMessageClicked: (headerText, message) => messageDialog.show("error", headerText, message)
        }
        OperationProgressManager {
            id: operationProgressManager
            Layout.alignment: Qt.AlignRight
        }
        ChatNotificationFrame {
            id: chatNotificationFrame
            Layout.alignment: Qt.AlignRight
            enabled: settingDialog.settings.enableChatNotification
            visible: enabled
            onRequestAddChatColumn: (uuid) => {
                console.log("onRequestAddChatColumn:" + uuid)
                if(columnManageModel.contains(uuid, 7)){
                    var index = columnManageModel.indexOf(uuid, 7, 0)
                    var position = columnManageModel.getPosition(index)
                    console.log("  already contains:" + index + ", " + position)
                    if(position >= 0){
                        scrollView.showColumn(position)
                    }
                }else{
                    columnManageModel.append(uuid,
                                             7, false, 300000, 500,
                                             settingDialog.settings.imageLayoutType,
                                             qsTr("Chat list"), "", [])
                    scrollView.showRightMost()
                }
            }
        }
        RealtimeFeedStatus {
            id: realtimeFeedStatus
            Layout.alignment: Qt.AlignRight
            visible: settingDialog.settings.displayRealtimeFeedStatus
            theme: settingDialog.settings.theme
        }
    }

    PostDialogManager {
        id: postDialogRepeater
        parentWidth: appWindow.width
        parentHeight: appWindow.height
        accountModel: accountListModel
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
        onRequestOpenScheduledPostList: (account_uuid) => {
            scheduledPostListDialog.defaultAccountUuid = account_uuid
            scheduledPostListDialog.open()
        }
        onScheduled: (account_uuid, scheduled_at, warning, authorization_url) => {
            var message = qsTr("The post has been scheduled for %1.")
                            .arg(scheduled_at.toLocaleString(Qt.locale(), Locale.ShortFormat))
            if(warning.length > 0){
                // スケジューラが未認可のときは認可するページへ案内する
                scheduledAuthorizationDialog.authorizationUrl = authorization_url
                scheduledAuthorizationDialog.show("normal", qsTr("Scheduled post"), message + "\n\n" + warning)
            }else{
                messageDialog.show("normal", qsTr("Scheduled post"), message)
            }
        }
        onRequestNotifyProgress: (itemId, contentId, headerText, message, fixedWidth) => operationProgressManager.notify(itemId, contentId, headerText, message, fixedWidth)
        onRequestClearProgress: (itemId, contentId) => operationProgressManager.clear(itemId, contentId)
        onRequestClearAllProgress: (itemId) => operationProgressManager.clearAll(itemId)
    }

    StandardDocumentDialog {
        id: standardDocumentDialog
        parentWidth: appWindow.width
        parentHeight: appWindow.height
        onErrorOccurred: (account_uuid, code, message) => appWindow.errorHandler(account_uuid, code, message)
        onRequestViewThread: (account_uuid, uri, column_key) => {
            // ドキュメントを開いたカラムにスレッドを表示する
            var row = columnManageModel.indexOf(column_key)
            if(row < 0){
                return
            }
            var loader = repeater.itemAt(row)   //ここのitemはloader自身
            if(loader && loader.item){
                loader.item.openThread(uri)
                scrollView.showColumn(columnManageModel.getPosition(row))
            }
        }
    }

    ImageFullView {
        id: imageFullView
        anchors.fill: parent
        visible: false
    }

    Rectangle {
        // カラムをドラッグ中にカーソルに追従する表示
        id: columnDragGhost
        visible: scrollView.dragKey !== ""
        z: 100
        width: columnDragGhostLayout.implicitWidth + 20
        height: columnDragGhostLayout.implicitHeight + 10
        radius: 3
        color: Material.backgroundColor
        border.width: 1
        border.color: Material.accentColor
        opacity: 0.9
        property string title: ""
        property string subTitle: ""
        ColumnLayout {
            id: columnDragGhostLayout
            anchors.centerIn: parent
            spacing: 0
            Label {
                text: columnDragGhost.title
                font.pointSize: AdjustedValues.f10
            }
            Label {
                text: columnDragGhost.subTitle
                font.pointSize: AdjustedValues.f8
                color: Material.color(Material.Grey)
            }
        }
    }

    DragAndDropArea {
        anchors.fill: parent
        anchors.margins: 5
        enabled: accountListModel.count > 0 && !appWindow.visibleDialogs
        onDropped: (urls) => postDialogRepeater.open(
                       "", "", "", "", "", "",
                       "", "", "", "", "", urls
                       )
    }


    Component.onCompleted: {
        if(accountListModel.count === 0){
            operationProgressManager.notify("accounts", "progress", qsTr("Loading account(s) ..."), "")
        }
        accountListModel.load()
    }
}
