pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material

import tech.relog.hagoromo.accountlistmodel 1.0
import tech.relog.hagoromo.scheduledpostlistmodel 1.0
import tech.relog.hagoromo.scheduledpostoperator 1.0
import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../parts"

// Chronoskyで予約した投稿の一覧
Dialog {
    id: scheduledPostListDialog
    modal: true
    x: (parent.width - width) * 0.5
    y: (parent.height - height) * 0.5
    title: qsTr("Scheduled posts")

    property int parentHeight: parent.height
    property alias accountModel: accountCombo.model
    property string defaultAccountUuid: ""
    // 選択中のアカウントで予約投稿を使えるか
    property bool allowed: false
    // Chronoskyのスケジューラを認可するページをブラウザで開いた
    property bool schedulerAuthorizationWaiting: false

    signal errorOccurred(string account_uuid, string code, string message)

    function currentAccountUuid(){
        return accountModel.item(accountCombo.currentIndex, AccountListModel.UuidRole)
    }

    function reload(){
        var row = accountCombo.currentIndex
        scheduledPostListModel.clear()
        if(row < 0){
            scheduledPostListDialog.allowed = false
            return
        }
        scheduledPostListDialog.allowed = accountModel.item(row, AccountListModel.AllowedChronoskyRole)
        if(!scheduledPostListDialog.allowed){
            return
        }
        var uuid = currentAccountUuid()
        scheduledPostListModel.setAccount(uuid)
        scheduledPostListModel.getLatest()
        usageOperator.setAccount(uuid)
        usageOperator.loadUsage()
    }

    onOpened: {
        var i = accountModel.indexAt(defaultAccountUuid)
        accountCombo.currentIndex = -1
        if(i >= 0){
            accountCombo.currentIndex = i
        } else {
            accountCombo.currentIndex = accountModel.getMainAccountIndex()
        }
        reload()
    }
    onClosed: {
        defaultAccountUuid = ""
        schedulerAuthorizationWaiting = false
        scheduledPostListModel.clear()
    }

    Connections {
        target: Qt.application
        function onStateChanged() {
            // ブラウザから戻ってきたらスケジューラの認可の状態を取り直す
            if(Qt.application.state === Qt.ApplicationActive &&
                    scheduledPostListDialog.visible &&
                    scheduledPostListDialog.schedulerAuthorizationWaiting && !usageOperator.running){
                scheduledPostListDialog.schedulerAuthorizationWaiting = false
                usageOperator.loadUsage()
            }
        }
    }

    ScheduledPostOperator {
        // 利用状況の表示と、編集時の日時の確認に使う
        id: usageOperator
        onErrorOccurred: (code, message) => scheduledPostListDialog.errorOccurred(scheduledPostListDialog.currentAccountUuid(), code, message)
    }

    ColumnLayout {
        spacing: AdjustedValues.s5

        ComboBox {
            id: accountCombo
            Layout.preferredWidth: 250 * AdjustedValues.ratio + AdjustedValues.i24
            Layout.preferredHeight: implicitHeight * AdjustedValues.ratio
            enabled: !scheduledPostListModel.running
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
                var row = accountCombo.currentIndex
                if(row >= 0){
                    accountAvatarLayout.source =
                            scheduledPostListDialog.accountModel.item(row, AccountListModel.AvatarRole)
                }
            }
            onActivated: scheduledPostListDialog.reload()
        }

        TabBar {
            id: statusTabBar
            Layout.preferredWidth: scheduledScrollView.width
            enabled: !scheduledPostListModel.running
            property var statuses: ["PENDING", "FAILED", "COMPLETED"]
            onCurrentIndexChanged: {
                scheduledPostListModel.status = statuses[currentIndex]
                if(scheduledPostListDialog.visible){
                    scheduledPostListDialog.reload()
                }
            }
            TabButton {
                font.pointSize: AdjustedValues.f10
                text: qsTr("Scheduled")
            }
            TabButton {
                font.pointSize: AdjustedValues.f10
                text: qsTr("Failed")
            }
            TabButton {
                font.pointSize: AdjustedValues.f10
                text: qsTr("Posted")
            }
        }

        Label {
            Layout.preferredWidth: scheduledScrollView.width
            visible: !scheduledPostListDialog.allowed
            wrapMode: Text.Wrap
            font.pointSize: AdjustedValues.f10
            text: accountCombo.currentIndex >= 0 &&
                  scheduledPostListDialog.accountModel.item(accountCombo.currentIndex, AccountListModel.AuthTypeRole) !== "oauth" ?
                      qsTr("Scheduled posts are available only for accounts logged in with OAuth.") :
                      qsTr("Scheduling a post requires permission to use Chronosky. Please log in to this account again.")
        }

        RowLayout {
            id: schedulerAuthorizationRow
            Layout.preferredWidth: scheduledScrollView.width
            // 予約日時が決まらないので、未認可かどうかだけを確認する
            property string code: {
                var known = usageOperator.schedulerAuthorizationKnown
                var authorized = usageOperator.schedulerAuthorized
                return usageOperator.checkSchedulerAuthorization(new Date(NaN))
            }
            visible: scheduledPostListDialog.allowed && code.length > 0
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.pointSize: AdjustedValues.f8
                color: Material.color(Material.Orange)
                text: usageOperator.checkMessage(schedulerAuthorizationRow.code)
            }
            Button {
                font.pointSize: AdjustedValues.f8
                text: qsTr("Authorize")
                onClicked: {
                    scheduledPostListDialog.schedulerAuthorizationWaiting = true
                    Qt.openUrlExternally(usageOperator.schedulerAuthorizationUrl)
                }
            }
        }

        ScrollView {
            id: scheduledScrollView
            Layout.preferredWidth: 500 * AdjustedValues.ratio
            Layout.preferredHeight: scheduledPostListDialog.parentHeight * 0.5
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            clip: true

            ListView {
                id: scheduledListView
                maximumFlickVelocity: AdjustedValues.maximumFlickVelocity
                clip: true
                spacing: AdjustedValues.s5

                onMovementEnded: {
                    if(atYEnd){
                        scheduledPostListModel.getNext()
                    }
                }

                model: ScheduledPostListModel {
                    id: scheduledPostListModel
                    onErrorOccurred: (code, message) => scheduledPostListDialog.errorOccurred(scheduledPostListDialog.currentAccountUuid(), code, message)
                    onFinishedUpdate: (success) => {
                        if(success){
                            editDialog.close()
                        }
                    }
                    onFinishedRemove: (success) => {
                        if(success){
                            // 予約中の件数が変わる
                            usageOperator.loadUsage()
                        }
                    }
                }
                footer: BusyIndicator {
                    width: scheduledListView.width - scheduledScrollView.ScrollBar.vertical.width
                    height: AdjustedValues.i32
                    visible: scheduledPostListModel.running
                }

                delegate: Frame {
                    id: contentRootFrame
                    required property int index
                    required property string scheduledPostId
                    required property string text
                    required property string scheduledAt
                    required property var scheduledAtDateTime
                    required property string status
                    required property string errorMsg
                    required property var imageThumbs
                    required property int imageCount
                    required property int threadCount
                    required property bool editable

                    width: scheduledListView.width - scheduledScrollView.ScrollBar.vertical.width
                    topPadding: 10
                    leftPadding: 10
                    rightPadding: 10
                    bottomPadding: 10

                    ColumnLayout {
                        id: contentRootLayout
                        width: parent.width

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                font.pointSize: AdjustedValues.f10
                                font.bold: true
                                text: contentRootFrame.scheduledAt
                            }
                            Item {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 1
                            }
                            IconButton {
                                Layout.preferredHeight: AdjustedValues.b26
                                visible: contentRootFrame.status === "PENDING"
                                // 予約時刻の2分前を過ぎると編集できない
                                enabled: contentRootFrame.editable && !scheduledPostListModel.running
                                iconSource: "../images/edit.png"
                                toolTipText: qsTr("Edit")
                                flat: true
                                onClicked: editDialog.openWith(contentRootFrame.scheduledPostId,
                                                               contentRootFrame.text,
                                                               contentRootFrame.scheduledAtDateTime)
                            }
                            IconButton {
                                Layout.preferredHeight: AdjustedValues.b26
                                visible: contentRootFrame.status === "PENDING"
                                enabled: !scheduledPostListModel.running
                                iconSource: "../images/delete.png"
                                toolTipText: qsTr("Delete")
                                flat: true
                                onClicked: {
                                    deleteConfirmationDialog.scheduledPostId = contentRootFrame.scheduledPostId
                                    deleteConfirmationDialog.show("normal", qsTr("Delete scheduled post?"),
                                                                  qsTr("This scheduled post will be deleted and will not be posted."))
                                }
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            font.pointSize: AdjustedValues.f10
                            lineHeight: 1.3
                            text: contentRootFrame.text
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: contentRootFrame.errorMsg.length > 0
                            wrapMode: Text.Wrap
                            font.pointSize: AdjustedValues.f8
                            color: Material.color(Material.Red)
                            text: contentRootFrame.errorMsg
                        }
                        RowLayout {
                            id: imagePreviewLayout
                            Layout.fillWidth: true
                            visible: contentRootFrame.imageThumbs.length > 0
                            // 枠からはみ出さないように先頭の4枚だけ表示し、合計の枚数は下の行で示す
                            Repeater {
                                model: contentRootFrame.imageThumbs.slice(0, 4)
                                Image {
                                    id: thumbImage
                                    required property int index
                                    required property string modelData
                                    // 4枚目に表示しきれなかった枚数を重ねる
                                    property int remainingCount: thumbImage.index === 3 ? contentRootFrame.imageCount - 4 : 0
                                    Layout.preferredWidth: (contentRootLayout.width - imagePreviewLayout.spacing * 3) / 4
                                    Layout.preferredHeight: Layout.preferredWidth
                                    fillMode: Image.PreserveAspectCrop
                                    source: modelData
                                    Rectangle {
                                        anchors.fill: parent
                                        visible: thumbImage.remainingCount > 0
                                        color: "#80000000"
                                        Label {
                                            anchors.centerIn: parent
                                            font.pointSize: AdjustedValues.f14
                                            font.bold: true
                                            color: "white"
                                            text: "+" + thumbImage.remainingCount
                                        }
                                    }
                                }
                            }
                        }
                        IconMessage {
                            visible: contentRootFrame.imageCount > 0
                            source: "../images/add_image.png"
                            text: qsTr("%s images").replace("%s", contentRootFrame.imageCount)
                        }
                        IconMessage {
                            visible: contentRootFrame.threadCount > 1
                            source: "../images/add_circle.png"
                            text: qsTr("%s more posts.").replace("%s", contentRootFrame.threadCount - 1)
                        }
                    }
                }
            }
        }

        Label {
            Layout.preferredWidth: scheduledScrollView.width
            visible: usageOperator.usageLoaded && scheduledPostListDialog.allowed
            wrapMode: Text.Wrap
            font.pointSize: AdjustedValues.f8
            text: qsTr("Plan: %1, Scheduled: %2/%3, This month: %4/%5")
                  .arg(usageOperator.planName)
                  .arg(usageOperator.pendingPostsCount)
                  .arg(usageOperator.pendingPostsLimit)
                  .arg(usageOperator.monthlyPostsCount)
                  .arg(usageOperator.monthlyPostsLimit)
        }

        RowLayout {
            Button {
                flat: true
                font.pointSize: AdjustedValues.f10
                text: qsTr("Close")
                onClicked: scheduledPostListDialog.close()
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
            }
            Button {
                flat: true
                enabled: scheduledPostListDialog.allowed && !scheduledPostListModel.running
                font.pointSize: AdjustedValues.f10
                text: qsTr("Reload")
                onClicked: scheduledPostListDialog.reload()
            }
        }
    }

    MessageDialog {
        id: deleteConfirmationDialog
        useCancel: true
        acceptButtonText: qsTr("Delete")
        property string scheduledPostId: ""
        onAccepted: {
            if(deleteConfirmationDialog.scheduledPostId.length > 0){
                scheduledPostListModel.remove(deleteConfirmationDialog.scheduledPostId)
            }
        }
    }

    // 予約の本文と日時を変更する
    Dialog {
        id: editDialog
        modal: true
        x: (scheduledPostListDialog.width - width) * 0.5
        y: (scheduledPostListDialog.height - height) * 0.5
        title: qsTr("Edit scheduled post")

        property string scheduledPostId: ""
        property string originalText: ""
        property string checkCode: {
            // 利用状況を取得したら確認し直す
            var loaded = usageOperator.usageLoaded
            return usageOperator.checkScheduledTime(editDateTimePicker.value)
        }

        function openWith(id, text, scheduled_at){
            editDialog.scheduledPostId = id
            editDialog.originalText = text
            editTextArea.text = text
            editDateTimePicker.setDateTime(scheduled_at)
            editDialog.open()
        }

        onOpened: editDateTimePicker.forceLayout()

        ColumnLayout {
            ScrollView {
                Layout.preferredWidth: editDateTimePicker.width
                Layout.preferredHeight: 120 * AdjustedValues.ratio
                TextArea {
                    id: editTextArea
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    font.pointSize: AdjustedValues.f10
                }
            }
            ScheduleDateTimePicker {
                id: editDateTimePicker
            }
            Label {
                Layout.preferredWidth: editDateTimePicker.width
                visible: text.length > 0
                wrapMode: Text.Wrap
                font.pointSize: AdjustedValues.f8
                color: Material.color(Material.Red)
                text: usageOperator.checkMessage(editDialog.checkCode)
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                Button {
                    flat: true
                    font.pointSize: AdjustedValues.f10
                    text: qsTr("Cancel")
                    onClicked: editDialog.close()
                }
                Button {
                    enabled: editDialog.checkCode.length === 0 &&
                             editTextArea.text.length > 0 &&
                             !scheduledPostListModel.running
                    font.pointSize: AdjustedValues.f10
                    text: qsTr("Save")
                    onClicked: {
                        // 変更していない本文は送らない
                        var text = (editTextArea.text === editDialog.originalText) ? "" : editTextArea.text
                        scheduledPostListModel.update(editDialog.scheduledPostId, text, editDateTimePicker.value)
                    }
                    BusyIndicator {
                        anchors.fill: parent
                        anchors.margins: 3
                        visible: scheduledPostListModel.running
                    }
                }
            }
        }
    }
}
