import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

import tech.relog.hagoromo.singleton 1.0

import "../compat"

RowLayout {
    id: headerLayout
    clip: true

    property int layoutWidth: 300
    property string displayName: ""
    property string handle: ""
    property string indexedAt: ""
    property bool edited: false
    property string verificationState: "none"

    Label {
        id: displayNameText
        Layout.maximumWidth: headerLayout.layoutWidth / 2
        Layout.alignment: Qt.AlignTop
        font.pointSize: AdjustedValues.f10
        elide: Text.ElideRight
        text: headerLayout.displayName
    }
    Label {
        id: handleText
        Layout.maximumWidth: headerLayout.layoutWidth - displayNameText.width -
                             indexAtText.width - headerLayout.spacing * 4 -
                             handleText.height -
                             (editedImage.visible ? editedImage.width + headerLayout.spacing : 0)
        Layout.alignment: Qt.AlignBottom
        elide: Text.ElideRight
        opacity: 0.8
        font.pointSize: AdjustedValues.f8
        text: headerLayout.handle
    }
    Image {
        Layout.preferredWidth: handleText.height
        Layout.preferredHeight: handleText.height
        fillMode: Image.PreserveAspectFit
        visible: (headerLayout.verificationState !== "none")
        source: headerLayout.verificationState === "verifier" ?
                    "../images/verifier.png" : "../images/verified.png"
        layer.enabled: true
        layer.effect: ColorOverlayC {
            color: Material.color(Material.Blue)
        }
    }
    Item {
        id: spacerLine1Item
        Layout.fillWidth: true
        Layout.preferredHeight: 1
    }
    Image {
        id: editedImage
        Layout.preferredWidth: AdjustedValues.i12
        Layout.preferredHeight: AdjustedValues.i12
        Layout.alignment: Qt.AlignVCenter
        fillMode: Image.PreserveAspectFit
        visible: headerLayout.edited
        opacity: 0.8
        source: "../images/edit.png"
        layer.enabled: true
        layer.effect: ColorOverlayC {
            color: indexAtText.color
        }
    }
    Label {
        id: indexAtText
        Layout.alignment: Qt.AlignBottom
        Layout.minimumWidth: contentWidth
        opacity: 0.8
        font.pointSize: AdjustedValues.f8
        text: headerLayout.indexedAt
    }
}
