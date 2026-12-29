import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15
import tech.relog.hagoromo.singleton 1.0

import "../controls"

ColumnLayout {
    anchors.fill: parent
    anchors.margins: 1
    spacing: 0

    property bool ready: false
    property alias post: post
    property alias search: search
    property alias scheduledPosts: scheduledPosts
    property alias addColumn: addColumn
    property alias moderation: moderation
    property alias account: account
    property alias setting: setting

    IconButton {
        id: post
        width: parent.width
        Layout.preferredWidth: parent.width
        Layout.preferredHeight: AdjustedValues.b36
        enabled: parent.ready
        display: AbstractButton.IconOnly
        iconSource: "../images/edit.png"
        toolTipText: qsTr("New post")
        //                    iconText: qsTr("New Post")
        onWidthChanged: console.log("post:" + width)
    }

    IconButton {
        id: search
        width: parent.width
        Layout.preferredWidth: parent.width
        Layout.preferredHeight: AdjustedValues.b36
        enabled: parent.ready
        display: AbstractButton.IconOnly
        iconSource: "../images/search.png"
        toolTipText: qsTr("Search")
        onWidthChanged: console.log("search:" + width)
    }

    IconButton {
        id: scheduledPosts
        width: parent.width
        Layout.preferredWidth: parent.width
        Layout.preferredHeight: AdjustedValues.b36
        enabled: parent.ready
        display: AbstractButton.IconOnly
        iconSource: "../images/schedule.png"
        toolTipText: qsTr("Scheduled posts")
    }

    Item {
        Layout.preferredWidth: 1
        Layout.fillHeight: true
    }

    IconButton {
        id: addColumn
        width: parent.width
        Layout.preferredWidth: parent.width
        Layout.preferredHeight: AdjustedValues.b36
        enabled: parent.ready
        display: AbstractButton.IconOnly
        iconSource: "../images/column.png"
        toolTipText: qsTr("Add column")
        //                    iconText: qsTr("Add column")
    }

    IconButton {
        id: moderation
        width: parent.width
        Layout.preferredWidth: parent.width
        Layout.preferredHeight: AdjustedValues.b36
        visible: false
        enabled: parent.ready
        display: AbstractButton.IconOnly
        iconSource: "../images/hand.png"
        toolTipText: qsTr("Moderation")
    }

    IconButton {
        id: account
        width: parent.width
        Layout.preferredWidth: parent.width
        Layout.preferredHeight: AdjustedValues.b36
        display: AbstractButton.IconOnly
        iconSource: "../images/account.png"
        toolTipText: qsTr("Account")
        //                    iconText: qsTr("Account")
    }

    IconButton {
        id: setting
        width: parent.width
        Layout.preferredWidth: parent.width
        Layout.preferredHeight: AdjustedValues.b36
        display: AbstractButton.IconOnly
        iconSource: "../images/settings.png"
        toolTipText: qsTr("Settings")
        //                    iconText: qsTr("Settings")
    }
}
