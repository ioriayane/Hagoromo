import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.standardsite.standarddocumentmodel 1.0
import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../compat"

// Standard.siteのドキュメント1件の全文表示
// ドキュメントのat-uriだけを受け取り、内容はここで取得する
ScrollView {
    id: documentContent
    ScrollBar.vertical.policy: ScrollBar.AsNeeded
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    contentWidth: availableWidth
    clip: true

    property string accountUuid: ""
    property string uri: ""
    // リンクカードから開いたときのリンク先
    property string linkUrl: ""
    // 取得できたドキュメントのタイトル(タブの表示用)
    readonly property string title: documentRepeater.count > 0 ? documentRepeater.itemAt(0).title : ""
    readonly property bool loaded: documentRepeater.count > 0
    readonly property bool failed: documentModel.finished && !documentModel.running && !loaded

    signal requestViewThread(string uri)
    signal errorOccurred(string code, string message)

    function reload() {
        documentModel.setAccount(documentContent.accountUuid)
        documentModel.uri = documentContent.uri
        documentModel.getLatest()
    }

    Component.onCompleted: reload()

    StandardDocumentModel {
        id: documentModel
        property bool finished: false
        onRunningChanged: {
            if(!running){
                finished = true
            }
        }
        onErrorOccurred: (code, message) => documentContent.errorOccurred(code, message)
    }

    ColumnLayout {
        width: documentContent.availableWidth
        spacing: 0

        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 10
            Layout.preferredWidth: AdjustedValues.i24
            Layout.preferredHeight: AdjustedValues.i24
            visible: documentModel.running
        }
        Label {
            Layout.preferredWidth: parent.width
            Layout.margins: 10
            visible: documentContent.failed
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            font.pointSize: AdjustedValues.f10
            color: Material.color(Material.Grey)
            text: qsTr("The document could not be loaded.")
        }
        IconButton {
            // 読み込めなかったときもリンクカードから開いた場合は元のリンク先を開けるようにする
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredHeight: AdjustedValues.b24
            visible: documentContent.failed && documentContent.linkUrl.length > 0
            iconSource: "../images/open_in_other.png"
            iconText: qsTr("Open link")
            font.pointSize: AdjustedValues.f8
            onClicked: Qt.openUrlExternally(documentContent.linkUrl)
        }

        Repeater {
            id: documentRepeater
            model: documentModel
            delegate: ColumnLayout {
                id: documentLayout
                Layout.preferredWidth: documentContent.availableWidth
                spacing: 5

                required property string title
                required property string publicationName
                required property string publicationIcon
                required property string publishedAt
                required property string updatedAt
                required property string description
                required property string textContent
                required property string coverImage
                required property var labels
                required property string permalink
                required property bool permalinkReady
                required property string bskyPostUri

                property bool contentRevealed: false
                readonly property bool hasLabels: labels !== undefined && labels.length > 0
                readonly property bool contentVisible: !hasLabels || contentRevealed
                readonly property int basisWidth: documentContent.availableWidth - 20
                // スレッドを開けるのはBlueskyのポストを指しているときだけ
                // リンクカードのURLとドキュメントのURLが一致しない(確認できない場合も含む)
                readonly property bool linkMismatch: documentContent.linkUrl.length > 0 && permalinkReady &&
                                                     !documentModel.isSameUrl(documentContent.linkUrl, permalink)
                readonly property bool hasBskyPost: bskyPostUri.startsWith("at://") &&
                                                    bskyPostUri.split("/").length === 5 &&
                                                    bskyPostUri.split("/")[3] === "app.bsky.feed.post"

                RowLayout {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    Layout.topMargin: 10
                    visible: documentLayout.publicationName.length > 0
                    spacing: 3
                    Image {
                        Layout.preferredWidth: AdjustedValues.i16
                        Layout.preferredHeight: AdjustedValues.i16
                        Layout.alignment: Qt.AlignVCenter
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        visible: source.toString().length > 0 && status !== Image.Error
                        source: documentLayout.publicationIcon
                    }
                    Image {
                        Layout.preferredWidth: AdjustedValues.i12
                        Layout.preferredHeight: AdjustedValues.i12
                        Layout.alignment: Qt.AlignVCenter
                        visible: documentLayout.publicationIcon.length === 0
                        layer.enabled: true
                        layer.effect: ColorOverlayC {
                            color: Material.color(Material.Grey)
                        }
                        source: "../images/document.png"
                    }
                    Label {
                        Layout.fillWidth: true
                        font.pointSize: AdjustedValues.f8
                        color: Material.color(Material.Grey)
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: documentLayout.publicationName
                    }
                }
                Label {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    Layout.topMargin: documentLayout.publicationName.length > 0 ? 0 : 10
                    font.pointSize: AdjustedValues.f14
                    font.bold: true
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    textFormat: Text.PlainText
                    text: documentLayout.title
                }
                Label {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    font.pointSize: AdjustedValues.f8
                    color: Material.color(Material.Grey)
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    text: documentLayout.updatedAt.length > 0
                          ? qsTr("Published: %1  Updated: %2").arg(documentLayout.publishedAt).arg(documentLayout.updatedAt)
                          : qsTr("Published: %1").arg(documentLayout.publishedAt)
                }
                // リンクカードのURLとドキュメントのURLが違う
                // (ポストに関連付けられたドキュメントはポストの作成者が自由に指定できるため)
                RowLayout {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    visible: documentLayout.linkMismatch
                    spacing: 5
                    Image {
                        Layout.preferredWidth: AdjustedValues.i16
                        Layout.preferredHeight: AdjustedValues.i16
                        Layout.alignment: Qt.AlignTop
                        layer.enabled: true
                        layer.effect: ColorOverlayC {
                            color: Material.color(Material.Orange)
                        }
                        source: "../images/warning.png"
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WrapAnywhere
                        textFormat: Text.PlainText
                        font.pointSize: AdjustedValues.f8
                        color: Material.color(Material.Orange)
                        text: documentLayout.permalink.length > 0
                              ? qsTr("The URL of this document is different from the link.\nLink: %1\nDocument: %2")
                                .arg(documentContent.linkUrl).arg(documentLayout.permalink)
                              : qsTr("The URL of this document could not be confirmed.\nLink: %1")
                                .arg(documentContent.linkUrl)
                    }
                }
                RowLayout {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    spacing: 5
                    IconButton {
                        Layout.preferredHeight: AdjustedValues.b24
                        visible: documentLayout.permalink.length > 0
                        iconSource: "../images/open_in_other.png"
                        iconText: qsTr("Open in browser")
                        font.pointSize: AdjustedValues.f8
                        onClicked: Qt.openUrlExternally(documentLayout.permalink)
                    }
                    IconButton {
                        // ドキュメントのURLと違うときは元のリンク先も開けるようにする
                        Layout.preferredHeight: AdjustedValues.b24
                        visible: documentLayout.linkMismatch
                        iconSource: "../images/open_in_other.png"
                        iconText: qsTr("Open link")
                        font.pointSize: AdjustedValues.f8
                        onClicked: Qt.openUrlExternally(documentContent.linkUrl)
                    }
                    IconButton {
                        Layout.preferredHeight: AdjustedValues.b24
                        visible: documentLayout.hasBskyPost
                        iconSource: "../images/thread.png"
                        iconText: qsTr("Open Bluesky thread")
                        font.pointSize: AdjustedValues.f8
                        onClicked: documentContent.requestViewThread(documentLayout.bskyPostUri)
                    }
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                    }
                }
                RowLayout {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    visible: documentLayout.hasLabels
                    spacing: 5
                    TagLabel {
                        Layout.alignment: Qt.AlignVCenter
                        fontPointSize: AdjustedValues.f8
                        color: Material.color(Material.Orange,
                                              Material.theme === Material.Light ? Material.Shade100 : Material.Shade800)
                        source: "../images/warning.png"
                        textFormat: Text.PlainText
                        text: documentLayout.hasLabels ? documentLayout.labels.join(", ") : ""
                    }
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                    }
                    IconButton {
                        Layout.preferredHeight: AdjustedValues.b24
                        font.pointSize: AdjustedValues.f8
                        iconText: documentLayout.contentRevealed ? qsTr("Hide") : qsTr("Show")
                        onClicked: documentLayout.contentRevealed = !documentLayout.contentRevealed
                    }
                }
                ImageWithIndicator {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.preferredHeight: documentLayout.basisWidth * 0.5
                    Layout.leftMargin: 10
                    visible: documentLayout.coverImage.length > 0 && documentLayout.contentVisible
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    source: visible ? documentLayout.coverImage : ""
                }
                TextEdit {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    Layout.topMargin: 5
                    visible: documentLayout.contentVisible && text.length > 0
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                    textFormat: TextEdit.PlainText
                    font.pointSize: AdjustedValues.f10
                    color: Material.foreground
                    selectionColor: Material.accentColor
                    // 平文の本文がないときは概要を表示する
                    text: documentLayout.textContent.length > 0 ? documentLayout.textContent
                                                                : documentLayout.description
                }
                Label {
                    Layout.preferredWidth: documentLayout.basisWidth
                    Layout.leftMargin: 10
                    Layout.topMargin: 5
                    visible: documentLayout.textContent.length === 0
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    font.pointSize: AdjustedValues.f8
                    color: Material.color(Material.Grey)
                    text: qsTr("The full text of this document is not available. Please open it in your browser.")
                }
                Item {
                    Layout.preferredHeight: 10
                    Layout.preferredWidth: 1
                }
            }
        }
    }
}
