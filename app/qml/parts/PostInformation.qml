import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.singleton 1.0

import "../compat"

ColumnLayout {
    id: postInformationLayout
    spacing: 0

    property bool edited: false
    property bool editedClickable: true // 編集履歴を開けるか
    property alias tagsLayout: tagsLayout
    property alias labelsLayout: labelsLayout
    property alias languagesLayout: languagesLayout
    property alias createdAtLongLabel: createdAtLongLabel
    property alias indexedAtLongLabel: indexedAtLongLabel
    property alias viewCountLabel: viewCountLabel
    property alias viaTagLabel: viaTagLabel

    signal clickedEdited()

    TagLabelLayout {
        id: tagsLayout
        Layout.preferredWidth: parent.width
        Layout.topMargin: 5
        visible: count > 0
        iconSource: "../images/tag.png"
        tagSpacing: 5
    }
    TagLabelLayout {
        id: labelsLayout
        Layout.preferredWidth: parent.width
        Layout.topMargin: 5
        visible: count > 0
        tagSpacing: 2
    }
    TagLabelLayout {
        id: languagesLayout
        Layout.preferredWidth: parent.width
        Layout.topMargin: 5
        visible: count > 0
        iconSource: "../images/language.png"
        tagSpacing: 5
    }

    Label {
        id: createdAtLongLabel
        Layout.topMargin: 5
        visible: text.length > 0
        font.pointSize: AdjustedValues.f8
        color: Material.color(Material.Grey)
    }
    RowLayout {
        Layout.topMargin: 5
        spacing: 10
        visible: indexedAtLongLabel.text.length > 0
        Label {
            id: indexedAtLongLabel
            font.pointSize: AdjustedValues.f8
            color: Material.color(Material.Grey)
        }
        MouseArea {
            id: editedMouseArea
            Layout.preferredWidth: editedLayout.implicitWidth
            Layout.preferredHeight: editedLayout.implicitHeight
            visible: postInformationLayout.edited
            enabled: postInformationLayout.editedClickable
            hoverEnabled: true
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: postInformationLayout.clickedEdited()
            RowLayout {
                id: editedLayout
                spacing: 3
                Image {
                    Layout.preferredWidth: AdjustedValues.i12
                    Layout.preferredHeight: AdjustedValues.i12
                    fillMode: Image.PreserveAspectFit
                    source: "../images/edit.png"
                    layer.enabled: true
                    layer.effect: ColorOverlayC {
                        color: editedLabel.color
                    }
                }
                Label {
                    id: editedLabel
                    font.pointSize: AdjustedValues.f8
                    font.underline: editedMouseArea.enabled && editedMouseArea.containsMouse
                    color: Material.color(Material.Grey)
                    text: qsTr("Edited")
                }
            }
        }
    }
    Label {
        id: viewCountLabel
        Layout.topMargin: 3
        visible: text.length > 0
        font.pointSize: AdjustedValues.f8
        color: Material.color(Material.Grey)
    }
    Label {
        id: viaTagLabel
        Layout.topMargin: 3
        visible: text.length > 0
        font.pointSize: AdjustedValues.f8
        color: Material.color(Material.Grey)
    }
}
