import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../compat"
import "../parts"

// Standard.siteのドキュメントの全文表示(モードレス)
// ダイアログは1つだけで、開いている状態で別のドキュメントを開くとタブを追加する
Item {
    id: documentDialogItem

    property int parentWidth: 800
    property int parentHeight: 600

    readonly property bool opened: documentDialog.visible
    readonly property int minimumWidth: 300
    readonly property int minimumHeight: 200
    // ダイアログの余白
    readonly property int edgePadding: 6
    // サイズ変更をつかめる幅(半分はダイアログの外側にはみ出す)
    readonly property int grip: 10
    // 角のサイズ変更をつかめる大きさ(角が丸いので辺より広くとる)
    readonly property int cornerGrip: grip * 2

    // 位置とサイズ(SettingsCで保存。-1は未保存)
    property int dialogX: -1
    property int dialogY: -1
    property int dialogWidth: -1
    property int dialogHeight: -1

    SettingsC {
        category: "StandardDocumentDialog"
        property alias dialogX: documentDialogItem.dialogX
        property alias dialogY: documentDialogItem.dialogY
        property alias dialogWidth: documentDialogItem.dialogWidth
        property alias dialogHeight: documentDialogItem.dialogHeight
    }

    // column_key: スレッドを開くカラム
    signal requestViewThread(string account_uuid, string uri, string column_key)
    signal errorOccurred(string account_uuid, string code, string message)

    // link_url: リンクカードから開くときのリンク先(ドキュメントのURLと違えば注意を表示する)
    function openDocument(account_uuid, uri, column_key, link_url) {
        if(!uri.startsWith("at://")){
            return
        }
        if(link_url === undefined){
            link_url = ""
        }
        for(var i=0; i<documentListModel.count; i++){
            if(documentListModel.get(i).uri === uri){
                // 同じドキュメントは開いているタブに切り替える
                // スレッドは最後に開いたカラムに表示するので呼び出し元を更新する
                documentListModel.setProperty(i, "accountUuid", account_uuid)
                documentListModel.setProperty(i, "columnKey", column_key)
                documentListModel.setProperty(i, "linkUrl", link_url)
                tabBar.setCurrentIndex(i)
                open()
                return
            }
        }
        documentListModel.append({
                                     "accountUuid": account_uuid,
                                     "uri": uri,
                                     "columnKey": column_key,
                                     "linkUrl": link_url,
                                     "title": "",
                                     "failed": false
                                 })
        tabBar.setCurrentIndex(documentListModel.count - 1)
        open()
    }

    function closeDocument(index) {
        if(index < 0 || index >= documentListModel.count){
            return
        }
        documentListModel.remove(index)
        if(documentListModel.count === 0){
            documentDialog.close()
        }
    }

    function open() {
        if(documentDialog.visible){
            documentDialog.forceActiveFocus()
            return
        }
        // 保存したサイズと位置をウインドウに収まる範囲で使う
        var w = documentDialogItem.dialogWidth > 0 ? documentDialogItem.dialogWidth : 600 * AdjustedValues.ratio
        var h = documentDialogItem.dialogHeight > 0 ? documentDialogItem.dialogHeight : parentHeight * 0.8
        w = Math.max(minimumWidth, Math.min(w, parentWidth))
        h = Math.max(minimumHeight, Math.min(h, parentHeight))
        var x = documentDialogItem.dialogX >= 0 ? documentDialogItem.dialogX : (parentWidth - w) * 0.5
        var y = documentDialogItem.dialogY >= 0 ? documentDialogItem.dialogY : (parentHeight - h) * 0.5
        documentDialog.width = w
        documentDialog.height = h
        dialogPosition.x = Math.max(0, Math.min(x, parentWidth - w))
        dialogPosition.y = Math.max(0, Math.min(y, parentHeight - h))
        documentDialog.open()
    }

    function saveGeometry() {
        documentDialogItem.dialogX = dialogPosition.x
        documentDialogItem.dialogY = dialogPosition.y
        documentDialogItem.dialogWidth = documentDialog.width
        documentDialogItem.dialogHeight = documentDialog.height
    }

    ListModel {
        id: documentListModel
    }

    // 端と角のドラッグでサイズを変更する
    // 本文より手前(内側)と背景(ダイアログの外側にはみ出す部分)の両方に置く
    Component {
        id: resizeHandlesComponent
        Item {
            Repeater {
                model: [
                    { l: true,  t: true,  r: false, b: false, cursor: Qt.SizeFDiagCursor },
                    { l: false, t: true,  r: false, b: false, cursor: Qt.SizeVerCursor },
                    { l: false, t: true,  r: true,  b: false, cursor: Qt.SizeBDiagCursor },
                    { l: false, t: false, r: true,  b: false, cursor: Qt.SizeHorCursor },
                    { l: false, t: false, r: true,  b: true,  cursor: Qt.SizeFDiagCursor },
                    { l: false, t: false, r: false, b: true,  cursor: Qt.SizeVerCursor },
                    { l: true,  t: false, r: false, b: true,  cursor: Qt.SizeBDiagCursor },
                    { l: true,  t: false, r: false, b: false, cursor: Qt.SizeHorCursor }
                ]
                MouseArea {
                    id: resizeHandle
                    required property var modelData
                    readonly property int grip: documentDialogItem.grip
                    readonly property int corner: documentDialogItem.cornerGrip
                    readonly property bool horizontalOnly: !modelData.t && !modelData.b
                    readonly property bool verticalOnly: !modelData.l && !modelData.r
                    readonly property bool isCorner: !horizontalOnly && !verticalOnly
                    z: 10
                    // 辺は角の間に置き、角は辺より大きくとる
                    x: modelData.l ? -grip / 2
                                   : (modelData.r ? parent.width + grip / 2 - width : corner - grip / 2)
                    y: modelData.t ? -grip / 2
                                   : (modelData.b ? parent.height + grip / 2 - height : corner - grip / 2)
                    width: isCorner ? corner : (verticalOnly ? parent.width - corner * 2 + grip : grip)
                    height: isCorner ? corner : (horizontalOnly ? parent.height - corner * 2 + grip : grip)
                    cursorShape: modelData.cursor
                    hoverEnabled: true
                    preventStealing: true

                    property point pressedPos: Qt.point(0, 0)
                    property rect pressedGeometry: Qt.rect(0, 0, 0, 0)

                    onPressed: (mouse) => {
                        pressedPos = mapToItem(documentDialogItem, mouse.x, mouse.y)
                        pressedGeometry = Qt.rect(dialogPosition.x, dialogPosition.y,
                                                  documentDialog.width, documentDialog.height)
                        documentDialog.forceActiveFocus()
                    }
                    onPositionChanged: (mouse) => {
                        if(!pressed){
                            return
                        }
                        var p = mapToItem(documentDialogItem, mouse.x, mouse.y)
                        var dx = p.x - pressedPos.x
                        var dy = p.y - pressedPos.y
                        var g = pressedGeometry
                        var left = g.x
                        var top = g.y
                        var right = g.x + g.width
                        var bottom = g.y + g.height
                        if(modelData.l){
                            left = Math.max(0, Math.min(g.x + dx, right - documentDialogItem.minimumWidth))
                        }
                        if(modelData.r){
                            right = Math.min(documentDialogItem.parentWidth, Math.max(right + dx, left + documentDialogItem.minimumWidth))
                        }
                        if(modelData.t){
                            top = Math.max(0, Math.min(g.y + dy, bottom - documentDialogItem.minimumHeight))
                        }
                        if(modelData.b){
                            bottom = Math.min(documentDialogItem.parentHeight, Math.max(bottom + dy, top + documentDialogItem.minimumHeight))
                        }
                        dialogPosition.x = left
                        dialogPosition.y = top
                        documentDialog.width = right - left
                        documentDialog.height = bottom - top
                    }
                    onReleased: documentDialogItem.saveGeometry()
                }
            }
        }
    }


    Item {
        id: dialogPosition
        width: documentDialog.width
        height: documentDialog.height

        Dialog {
            id: documentDialog
            modal: false
            closePolicy: Popup.NoAutoClose
            topPadding: documentDialogItem.edgePadding
            bottomPadding: documentDialogItem.edgePadding
            leftPadding: documentDialogItem.edgePadding
            rightPadding: documentDialogItem.edgePadding
            focus: true

            onClosed: {
                documentDialogItem.saveGeometry()
                documentListModel.clear()
            }

            background: Rectangle {
                border.color: documentDialog.activeFocus ? Material.color(Material.Grey, Material.Shade600) : Material.dialogColor
                color: Material.dialogColor
                radius: Material.dialogRoundedScale
                MouseArea {
                    // 余白部分のドラッグで移動する
                    anchors.fill: parent
                    cursorShape: Qt.SizeAllCursor
                    hoverEnabled: true
                    // 下に重なっているカラムのヘッダーのDragHandlerにドラッグを奪われないようにする
                    preventStealing: true
                    drag.target: dialogPosition
                    drag.minimumX: 0
                    drag.minimumY: 0
                    drag.maximumX: documentDialogItem.parentWidth - dialogPosition.width
                    drag.maximumY: documentDialogItem.parentHeight - dialogPosition.height
                    onPressed: documentDialog.forceActiveFocus()
                    onReleased: documentDialogItem.saveGeometry()
                }
                Loader {
                    anchors.fill: parent
                    sourceComponent: resizeHandlesComponent
                }
            }

            Shortcut {
                enabled: documentDialog.visible && documentDialog.activeFocus
                sequence: "Esc"
                onActivated: documentDialog.close()
            }

            // タブは本文の量や読み込み状態に関係なく常に上端に固定する
            contentItem: Item {
                RowLayout {
                    id: headerLayout
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: AdjustedValues.b30
                    spacing: 0
                    // タブの右側の空いている部分はドラッグで移動できるように残す
                    readonly property real availableTabWidth: Math.max(0, width - closeAllButton.width - AdjustedValues.b55)
                    readonly property real tabWidth: Math.min(AdjustedValues.b55 * 3,
                                                              Math.max(AdjustedValues.b55, availableTabWidth / Math.max(1, documentListModel.count)))
                    TabBar {
                        id: tabBar
                        Layout.preferredWidth: Math.min(headerLayout.tabWidth * documentListModel.count, headerLayout.availableTabWidth)
                        Layout.preferredHeight: AdjustedValues.b30
                        Layout.alignment: Qt.AlignBottom
                        // 高さを固定しないとTabButtonの暗黙の高さ(Materialのタッチターゲット)に合わせて
                        // TabBarが伸び、ダイアログからはみ出したり下線が文字に重なったりする
                        contentHeight: AdjustedValues.b30
                        Repeater {
                            model: documentListModel
                            TabButton {
                                id: tabButton
                                required property int index
                                required property string title
                                required property bool failed
                                width: headerLayout.tabWidth
                                height: AdjustedValues.b30
                                leftPadding: 8
                                rightPadding: 2
                                topPadding: 0
                                bottomPadding: 0
                                contentItem: RowLayout {
                                    spacing: 2
                                    Label {
                                        Layout.fillWidth: true
                                        Layout.alignment: Qt.AlignVCenter
                                        font.pointSize: AdjustedValues.f8
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                        color: tabButton.checked ? Material.accentColor : Material.foreground
                                        text: tabButton.title.length > 0 ? tabButton.title
                                                                         : (tabButton.failed ? qsTr("Unavailable") : qsTr("Loading..."))
                                    }
                                    IconButton {
                                        Layout.preferredHeight: AdjustedValues.b24
                                        Layout.alignment: Qt.AlignVCenter
                                        flat: true
                                        iconSource: "../images/close.png"
                                        iconSize: AdjustedValues.i12
                                        toolTipText: qsTr("Close")
                                        onClicked: documentDialogItem.closeDocument(tabButton.index)
                                    }
                                }
                            }
                        }
                    }
                    MouseArea {
                        id: headerDragArea
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        cursorShape: Qt.SizeAllCursor
                        hoverEnabled: true
                        // 下に重なっているカラムのヘッダーのDragHandlerにドラッグを奪われないようにする
                        preventStealing: true
                        drag.target: dialogPosition
                        drag.minimumX: 0
                        drag.minimumY: 0
                        drag.maximumX: documentDialogItem.parentWidth - dialogPosition.width
                        drag.maximumY: documentDialogItem.parentHeight - dialogPosition.height
                        onPressed: documentDialog.forceActiveFocus()
                        onReleased: documentDialogItem.saveGeometry()
                    }
                    IconButton {
                        id: closeAllButton
                        Layout.preferredHeight: AdjustedValues.b30
                        Layout.alignment: Qt.AlignVCenter
                        flat: true
                        iconSource: "../images/close.png"
                        toolTipText: qsTr("Close all")
                        onClicked: documentDialog.close()
                    }
                }
                StackLayout {
                    anchors.top: headerLayout.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    currentIndex: tabBar.currentIndex
                    Repeater {
                        model: documentListModel
                        StandardDocumentContent {
                            accountUuid: model.accountUuid
                            uri: model.uri
                            linkUrl: model.linkUrl
                            onTitleChanged: {
                                if(index >= 0 && index < documentListModel.count){
                                    documentListModel.setProperty(index, "title", title)
                                }
                            }
                            onFailedChanged: {
                                if(index >= 0 && index < documentListModel.count){
                                    documentListModel.setProperty(index, "failed", failed)
                                }
                            }
                            onRequestViewThread: (uri) => documentDialogItem.requestViewThread(accountUuid, uri, model.columnKey)
                            onErrorOccurred: (code, message) => documentDialogItem.errorOccurred(accountUuid, code, message)
                        }
                    }
                }
                Loader {
                    x: -documentDialog.leftPadding
                    y: -documentDialog.topPadding
                    width: documentDialog.width
                    height: documentDialog.height
                    z: 100
                    sourceComponent: resizeHandlesComponent
                }
            }
        }
    }
}
