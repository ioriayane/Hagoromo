import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.controls.languagelistmodel 1.0
import tech.relog.hagoromo.posteditoperator 1.0
import tech.relog.hagoromo.systemtool 1.0
import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../data"

Dialog {
    id: editPostDialog
    modal: true
    x: (parent.width - width) * 0.5
    y: (parent.height - height) * 0.5
    title: qsTr("Edit post")
    closePolicy: Popup.NoAutoClose

    property var source: ({})       // TimelineListModel.editPostSource()の結果
    property var callback           // 編集に成功したときに呼ぶ

    property string initialText: ""
    property var languages: []
    property var alts: []
    property int remainingTime: 0   // 締め切りまでの時間（ミリ秒）
    property string errorMessage: ""

    readonly property bool expired: postEditOperator.loaded && remainingTime <= 0
    readonly property bool textChanged: postText.text !== initialText
    // TextAreaで改行コードが変わる場合があるので、入力していなければ元の本文を使う
    readonly property string editedText: textChanged ? postText.text : postEditOperator.text
    readonly property var missingTexts: postEditOperator.loaded ? postEditOperator.missingTexts(editedText) : []
    readonly property var unlinkedTexts: postEditOperator.loaded ? postEditOperator.unlinkedTexts(editedText) : []
    readonly property bool changed: postEditOperator.loaded &&
                                    postEditOperator.isChanged(editedText, languages, alts)
    readonly property bool validText: !textChanged ||
                                      (postText.realTextLength <= 300 &&
                                       systemTool.countBytes(postText.text) <= 3000 &&
                                       missingTexts.length === 0 &&
                                       (postText.text.trim().length > 0 || postEditOperator.hasEmbed))

    property alias account: account
    Account {
        id: account
    }
    signal errorOccurred(string account_uuid, string code, string message)

    function requestClose() {
        if(postEditOperator.running){
            return
        }
        if(changed){
            discardDialog.show("normal", "", qsTr("Discard changes?"))
        }else{
            editPostDialog.reject()
        }
    }
    function updateAlt(index, alt) {
        // 変更を通知するため配列ごと差し替える
        var new_alts = alts.slice()
        new_alts[index] = alt
        alts = new_alts
    }
    function formatTime(msec) {
        var sec = Math.ceil(msec / 1000)
        return Math.floor(sec / 60) + ":" + ("0" + (sec % 60)).slice(-2)
    }

    onOpened: {
        errorMessage = ""
        postEditOperator.setAccount(account.uuid)
        postEditOperator.load(source.uri, source.cid, source.indexedAt)
    }
    onClosed: {
        postEditOperator.clear()
        postText.clear()
        initialText = ""
        languages = []
        alts = []
        errorMessage = ""
        callback = undefined
    }

    Shortcut {  // Close
        enabled: editPostDialog.visible && !languageSelectionDialog.visible && !discardDialog.visible
        sequence: "Esc"
        onActivated: editPostDialog.requestClose()
    }

    Timer {
        interval: 1000
        repeat: true
        running: editPostDialog.visible && postEditOperator.loaded
        onTriggered: editPostDialog.remainingTime = postEditOperator.remainingTime()
    }

    SystemTool {
        id: systemTool
    }
    LanguageListModel {
        id: languageListModel
    }
    PostEditOperator {
        id: postEditOperator
        onLoadedChanged: {
            if(!loaded){
                return
            }
            postText.text = postEditOperator.text
            editPostDialog.initialText = postText.text
            editPostDialog.languages = postEditOperator.languages
            altRepeater.model = 0
            editPostDialog.alts = postEditOperator.alts
            altRepeater.model = postEditOperator.alts.length
            editPostDialog.remainingTime = postEditOperator.remainingTime()
            postText.forceActiveFocus()
        }
        onErrorOccurred: (code, message) => {
            editPostDialog.errorMessage = message.length > 0 ? message : code
            editPostDialog.errorOccurred(account.uuid, code, message)
        }
        onFinished: (success) => {
            if(success){
                const callback = editPostDialog.callback
                editPostDialog.accept()
                if(callback){
                    callback()
                }
            }
        }
    }

    LanguageSelectionDialog {
        id: languageSelectionDialog
        parent: editPostDialog.parent
        onAccepted: {
            // 一覧にない言語は残す
            var others = editPostDialog.languages.filter(
                        (lang) => languageListModel.convertLanguageNames([lang]).length === 0)
            var langs = selectedLanguages.concat(others)
            // 順序だけの違いは変更とみなさない
            if(langs.slice().sort().join() === postEditOperator.languages.slice().sort().join()){
                langs = postEditOperator.languages
            }
            editPostDialog.languages = langs
        }
    }
    MessageDialog {
        id: discardDialog
        parent: editPostDialog.parent
        useCancel: true
        acceptButtonText: qsTr("Discard")
        onAccepted: editPostDialog.reject()
    }

    ColumnLayout {
        spacing: AdjustedValues.s5

        RowLayout {
            Layout.fillWidth: true
            IconButton {
                enabled: postEditOperator.loaded && !postEditOperator.running
                iconSource: "../images/language.png"
                iconSize: AdjustedValues.i18
                toolTipText: qsTr("Post languages")
                iconText: languageListModel.convertLanguageNames(editPostDialog.languages).join(", ")
                flat: true
                onClicked: {
                    languageSelectionDialog.setSelectedLanguages(editPostDialog.languages)
                    languageSelectionDialog.open()
                }
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
            }
            Label {
                visible: postEditOperator.loaded
                font.pointSize: AdjustedValues.f10
                color: editPostDialog.remainingTime <= 30 * 1000 ? Material.color(Material.Red) : Material.foreground
                text: editPostDialog.expired ? qsTr("The time limit for editing has passed")
                                             : qsTr("Time left: %1").arg(editPostDialog.formatTime(editPostDialog.remainingTime))
            }
        }

        ScrollView {
            Layout.preferredWidth: 420 * AdjustedValues.ratio
            Layout.preferredHeight: 120 * AdjustedValues.ratio
            TextArea {
                id: postText
                verticalAlignment: TextInput.AlignTop
                // 失敗や期限切れのあとも本文を選択してコピーできるようにする
                readOnly: !postEditOperator.loaded || postEditOperator.running
                wrapMode: TextInput.WordWrap
                selectByMouse: true
                font.pointSize: AdjustedValues.f10
                property int realTextLength: systemTool.countText(text)
            }
            BusyIndicator {
                anchors.centerIn: parent
                visible: postEditOperator.running
            }
        }

        ScrollView {
            id: altScroll
            visible: altRepeater.count > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(altLayout.implicitHeight, 180 * AdjustedValues.ratio)
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                id: altLayout
                width: altScroll.availableWidth
                Item {
                    // 入力欄の枠に重なる見出しが欠けないようにする
                    Layout.preferredHeight: AdjustedValues.s5
                }
                Repeater {
                    id: altRepeater
                    model: 0
                    delegate: RowLayout {
                        id: altItem
                        required property int index
                        Image {
                            Layout.preferredWidth: AdjustedValues.i48
                            Layout.preferredHeight: AdjustedValues.i48
                            fillMode: Image.PreserveAspectCrop
                            source: editPostDialog.source.images && editPostDialog.source.images[altItem.index]
                                    ? editPostDialog.source.images[altItem.index] : ""
                        }
                        TextArea {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            readOnly: postEditOperator.running
                            wrapMode: TextInput.WordWrap
                            selectByMouse: true
                            font.pointSize: AdjustedValues.f10
                            placeholderText: qsTr("Alt text")
                            Component.onCompleted: text = editPostDialog.alts[altItem.index]
                            onTextChanged: {
                                if(activeFocus){
                                    editPostDialog.updateAlt(altItem.index, text)
                                }
                            }
                        }
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            visible: editPostDialog.missingTexts.length > 0
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            font.pointSize: AdjustedValues.f8
            color: Material.color(Material.Red)
            text: qsTr("Links, mentions and tags cannot be changed or removed: %1").arg(editPostDialog.missingTexts.join(", "))
        }
        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            visible: editPostDialog.unlinkedTexts.length > 0
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            font.pointSize: AdjustedValues.f8
            color: Material.color(Material.Orange)
            text: qsTr("These will not become links: %1").arg(editPostDialog.unlinkedTexts.join(", "))
        }
        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            visible: text.length > 0
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            font.pointSize: AdjustedValues.f8
            color: Material.color(Material.Red)
            text: editPostDialog.errorMessage
        }

        RowLayout {
            Button {
                flat: true
                enabled: !postEditOperator.running
                font.pointSize: AdjustedValues.f10
                text: qsTr("Cancel")
                onClicked: editPostDialog.requestClose()
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
            }
            Label {
                font.pointSize: AdjustedValues.f8
                color: postText.realTextLength > 300 ? Material.color(Material.Red) : Material.foreground
                text: 300 - postText.realTextLength
            }
            Button {
                font.pointSize: AdjustedValues.f10
                enabled: editPostDialog.changed &&
                         editPostDialog.validText &&
                         !editPostDialog.expired &&
                         !postEditOperator.running
                text: postEditOperator.loaded && postEditOperator.running ? qsTr("Saving ...") : qsTr("Save")
                onClicked: {
                    editPostDialog.errorMessage = ""
                    postEditOperator.save(editPostDialog.editedText, editPostDialog.languages, editPostDialog.alts)
                }
            }
        }
    }
}
