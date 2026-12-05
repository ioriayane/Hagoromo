import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../compat"

// Standard.siteのドキュメント1件分の表示
// 一覧の種類(プロフィール、購読しているサイトなど)に依存しないようにモデルのロールは使わない
ClickableFrame {
    id: documentFrame
    contentWidth: contentRootLayout.implicitWidth
    contentHeight: contentRootLayout.implicitHeight
    hoverEnabled: true
    style: "Post"
    topPadding: 10
    leftPadding: 10
    rightPadding: 10
    bottomPadding: 10

    property int layoutWidth: 100

    property string title: ""
    property string publicationName: ""
    property string publicationIcon: ""
    property string publishedAt: ""
    property string updatedAt: ""
    property string preview: ""
    property string coverImage: ""
    property var labels: []

    // セルフラベルが付いているときはカバー画像と本文を隠す
    property bool contentRevealed: false
    readonly property bool hasLabels: labels !== undefined && labels.length > 0

    ColumnLayout {
        id: contentRootLayout
        spacing: 3
        property int basisWidth: documentFrame.layoutWidth - documentFrame.leftPadding - documentFrame.rightPadding

        RowLayout {
            Layout.preferredWidth: contentRootLayout.basisWidth
            visible: documentFrame.publicationName.length > 0
            spacing: 3
            Image {
                Layout.preferredWidth: AdjustedValues.i16
                Layout.preferredHeight: AdjustedValues.i16
                Layout.alignment: Qt.AlignVCenter
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                visible: source.toString().length > 0 && status !== Image.Error
                source: documentFrame.publicationIcon
            }
            Image {
                Layout.preferredWidth: AdjustedValues.i12
                Layout.preferredHeight: AdjustedValues.i12
                Layout.alignment: Qt.AlignVCenter
                visible: documentFrame.publicationIcon.length === 0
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
                text: documentFrame.publicationName
            }
        }
        Label {
            Layout.preferredWidth: contentRootLayout.basisWidth
            font.pointSize: AdjustedValues.f10
            font.bold: true
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            textFormat: Text.PlainText
            text: documentFrame.title
        }
        Label {
            Layout.preferredWidth: contentRootLayout.basisWidth
            font.pointSize: AdjustedValues.f8
            color: Material.color(Material.Grey)
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            text: documentFrame.updatedAt.length > 0
                  ? qsTr("Published: %1  Updated: %2").arg(documentFrame.publishedAt).arg(documentFrame.updatedAt)
                  : qsTr("Published: %1").arg(documentFrame.publishedAt)
        }
        RowLayout {
            Layout.preferredWidth: contentRootLayout.basisWidth
            visible: documentFrame.hasLabels
            spacing: 5
            TagLabel {
                Layout.alignment: Qt.AlignVCenter
                fontPointSize: AdjustedValues.f8
                color: Material.color(Material.Orange,
                                      Material.theme === Material.Light ? Material.Shade100 : Material.Shade800)
                source: "../images/warning.png"
                textFormat: Text.PlainText
                text: documentFrame.hasLabels ? documentFrame.labels.join(", ") : ""
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
            }
            IconButton {
                Layout.preferredHeight: AdjustedValues.b24
                font.pointSize: AdjustedValues.f8
                iconText: documentFrame.contentRevealed ? qsTr("Hide") : qsTr("Show")
                onClicked: documentFrame.contentRevealed = !documentFrame.contentRevealed
            }
        }
        ImageWithIndicator {
            Layout.preferredWidth: contentRootLayout.basisWidth
            Layout.preferredHeight: contentRootLayout.basisWidth * 0.5
            visible: documentFrame.coverImage.length > 0 && (!documentFrame.hasLabels || documentFrame.contentRevealed)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            source: visible ? documentFrame.coverImage : ""
        }
        Label {
            Layout.preferredWidth: contentRootLayout.basisWidth
            visible: text.length > 0 && (!documentFrame.hasLabels || documentFrame.contentRevealed)
            font.pointSize: AdjustedValues.f10
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            maximumLineCount: 8
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: documentFrame.preview
        }
    }
}
