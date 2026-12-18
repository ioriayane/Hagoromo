import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.singleton 1.0

import "../controls"

Dialog {
    id: columnSettingDialog
    modal: true
    x: (parent.width - width) * 0.5
    y: (parent.height - height) * 0.5
    title: qsTr("Column settings")

    onOpened: {
        if(componentType === 11){
            // 言語を切り替えたときに選択項目を変更しないと初期表示の言語が変わらないのでいったん変更
            updateMethodCombo.currentIndex = -1
            updateMethodCombo.setByValue(realtimeCheckBox.checked ? 2 : (autoLoadingCheckbox.checked ? 1 : 0))
        }
    }

    property int parentWidth: parent.width

    property string columnKey: ""
    property int componentType: -1

    property alias autoLoadingCheckbox: autoLoadingCheckbox
    property alias autoLoadingIntervalCombo: autoLoadingIntervalCombo
    property alias realtimeCheckBox: realtimeCheckBox
    property alias columnWidthSlider: columnWidthSlider
    property alias imageLayoutCombobox: imageLayoutCombobox
    property alias visibleLikeCheckBox: visibleLikeCheckBox
    property alias visibleRepostCheckBox: visibleRepostCheckBox
    property alias visibleFollowCheckBox: visibleFollowCheckBox
    property alias visibleMentionCheckBox: visibleMentionCheckBox
    property alias visibleReplyCheckBox: visibleReplyCheckBox
    property alias visibleQuoteCheckBox: visibleQuoteCheckBox
    property alias visibleLikeViaRepostCheckBox: visibleLikeViaRepostCheckBox
    property alias visibleRepostViaRepostCheckBox: visibleRepostViaRepostCheckBox
    property alias visibleSubscribedPostCheckBox: visibleSubscribedPostCheckBox
    property alias visibleReplyToUnfollowedUsersCheckBox: visibleReplyToUnfollowedUsersCheckBox
    property alias visibleRepostOfOwnCheckBox: visibleRepostOfOwnCheckBox
    property alias visibleRepostOfFollowingUsersCheckBox: visibleRepostOfFollowingUsersCheckBox
    property alias visibleRepostOfUnfollowingUsersCheckBox: visibleRepostOfUnfollowingUsersCheckBox
    property alias visibleRepostOfMineCheckBox: visibleRepostOfMineCheckBox
    property alias visibleRepostByMeCheckBox: visibleRepostByMeCheckBox
    property alias aggregateReactionsCheckBox: aggregateReactionsCheckBox

    ColumnLayout {
        spacing: AdjustedValues.s5
        states: [
            State { // Timeline
                when: columnSettingDialog.componentType === 0
                PropertyChanges { target: autoLoadingCheckbox; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true }
                PropertyChanges { target: displayFrame; visible: true }
                PropertyChanges { target: visibleReplyToUnfollowedUsersCheckBox; visible: true }
                PropertyChanges { target: visibleRepostOfOwnCheckBox; visible: true }
                PropertyChanges { target: visibleRepostOfFollowingUsersCheckBox; visible: true }
                PropertyChanges { target: visibleRepostOfUnfollowingUsersCheckBox; visible: true }
                PropertyChanges { target: visibleRepostOfMineCheckBox; visible: true }
                PropertyChanges { target: visibleRepostByMeCheckBox; visible: true }
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // Notification
                when: columnSettingDialog.componentType === 1
                PropertyChanges { target: autoLoadingCheckbox; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true }
                PropertyChanges { target: displayFrame; visible: true }
                PropertyChanges { target: visibleLikeCheckBox; visible: true }
                PropertyChanges { target: visibleRepostCheckBox; visible: true }
                PropertyChanges { target: visibleFollowCheckBox; visible: true }
                PropertyChanges { target: visibleMentionCheckBox; visible: true }
                PropertyChanges { target: visibleReplyCheckBox; visible: true }
                PropertyChanges { target: visibleQuoteCheckBox; visible: true }
                PropertyChanges { target: visibleLikeViaRepostCheckBox; visible: true }
                PropertyChanges { target: visibleRepostViaRepostCheckBox; visible: true }
                PropertyChanges { target: visibleSubscribedPostCheckBox; visible: true }
                PropertyChanges { target: aggregateReactionsCheckBox; visible: true }
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // SearchPosts
                when: columnSettingDialog.componentType === 2
                PropertyChanges { target: autoLoadingCheckbox; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true }
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // SearchProfiles
                when: columnSettingDialog.componentType === 3
                PropertyChanges { target: autoLoadingCheckbox; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true }
                PropertyChanges { target: imageLayoutLabel; visible: false }
                PropertyChanges { target: imageLayoutCombobox; visible: false }
            },
            State { // CustomFeed
                when: columnSettingDialog.componentType === 4
                PropertyChanges { target: autoLoadingCheckbox; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true }
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // AuthorFeed
                when: columnSettingDialog.componentType === 5
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // ListFeed
                when: columnSettingDialog.componentType === 6
                PropertyChanges { target: autoLoadingCheckbox; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true }
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // ChatList
                when: columnSettingDialog.componentType === 7
                PropertyChanges { target: autoLoadingCheckbox; visible: false }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: false }
            },
            State { // ChatMessageList
                when: columnSettingDialog.componentType === 8
                PropertyChanges { target: autoLoadingCheckbox; visible: false }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: false }
            },
            State { // RealtimeFeed
                when: columnSettingDialog.componentType === 9
                PropertyChanges { target: autoLoadingCheckbox; visible: false }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: false }
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // Bookmark
                when: columnSettingDialog.componentType === 10
                PropertyChanges { target: autoLoadingCheckbox; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true }
                PropertyChanges { target: imageLayoutLabel; visible: true }
                PropertyChanges { target: imageLayoutCombobox; visible: true }
            },
            State { // StandardDocuments
                when: columnSettingDialog.componentType === 11
                // 自動更新とリアルタイム更新は排他なので、更新方法として1つを選ぶ
                PropertyChanges { target: autoLoadingCheckbox; visible: false }
                PropertyChanges { target: updateMethodLayout; visible: true }
                PropertyChanges { target: autoLoadingIntervalLayout; visible: true; enabled: updateMethodCombo.currentValue === 1 }
                PropertyChanges { target: imageLayoutLabel; visible: false }
                PropertyChanges { target: imageLayoutCombobox; visible: false }
            }
        ]

        RowLayout {
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                spacing: 0

                CheckBox {
                    id: autoLoadingCheckbox
                    topPadding: 10
                    bottomPadding: 10
                    font.pointSize: AdjustedValues.f10
                    text: qsTr("Auto loading")
                }
                RowLayout {
                    id: updateMethodLayout
                    Layout.topMargin: 10
                    visible: false
                    Label {
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Update method")
                    }
                    ComboBoxEx {
                        id: updateMethodCombo
                        Layout.fillWidth: true
                        // 既定では選択中の文言で幅が決まり、"None"選択時に他の選択肢が見切れるため、最長の文言に合わせる
                        implicitContentWidthPolicy: ComboBox.WidestText
                        Layout.preferredHeight: implicitHeight * AdjustedValues.ratio
                        model: ListModel {
                            ListElement { value: 0; text: qsTr("None") }
                            ListElement { value: 1; text: qsTr("Auto loading") }
                            ListElement { value: 2; text: qsTr("Realtime update") }
                        }
                        onActivated: {
                            autoLoadingCheckbox.checked = (currentValue === 1)
                            realtimeCheckBox.checked = (currentValue === 2)
                        }
                    }
                }
                RowLayout {
                    id: autoLoadingIntervalLayout
                    Layout.topMargin: 10
                    Label {
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Interval")
                    }
                    ComboBoxEx {
                        id: autoLoadingIntervalCombo
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight * AdjustedValues.ratio
                        model: ListModel {
                            ListElement { value: 60000; text: qsTr("1 min.") }
                            ListElement { value: 180000; text: qsTr("3 min.") }
                            ListElement { value: 300000; text: qsTr("5 min.") }
                            ListElement { value: 600000; text: qsTr("10 min.") }
                            ListElement { value: 900000; text: qsTr("15 min.") }
                            ListElement { value: 1200000; text: qsTr("20 min.") }
                        }
                    }
                }
                // リアルタイム更新の設定値の保持用(画面には更新方法として表示する)
                CheckBox {
                    id: realtimeCheckBox
                    visible: false
                }


                Label {
                    Layout.topMargin: 15
                    font.pointSize: AdjustedValues.f10
                    text: qsTr("Column width")
                }
                RowLayout {
                    Slider {
                        id: columnWidthSlider
                        Layout.preferredWidth: 250 * AdjustedValues.ratio
                        from: 300
                        to: 700
                        stepSize: 50
                        snapMode: Slider.SnapOnRelease
                    }
                    Label {
                        font.pointSize: AdjustedValues.f10
                        text: columnWidthSlider.value
                    }
                }


                Label {
                    id: imageLayoutLabel
                    Layout.topMargin: 15
                    font.pointSize: AdjustedValues.f10
                    visible: false
                    text: qsTr("Image layout")
                }
                ComboBoxEx {
                    id: imageLayoutCombobox
                    Layout.fillWidth: true
                    Layout.preferredHeight: implicitHeight * AdjustedValues.ratio
                    visible: false
                    model: ListModel {
                        ListElement { value: 0; text: qsTr("Compact") }
                        ListElement { value: 1; text: qsTr("Normal") }
                        ListElement { value: 2; text: qsTr("When one is whole") }
                        ListElement { value: 3; text: qsTr("All whole") }
                    }
                }
            }
            Frame {
                id: displayFrame
                Layout.leftMargin: 10
                Layout.fillHeight: true
                visible: false

                background: Item {
                    Rectangle {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.bottom: parent.bottom
                        width: 1
                        border.color: Material.color(Material.Grey)
                        border.width: 1
                        color: "transparent"
                    }
                }

                ColumnLayout {
                    spacing: AdjustedValues.s5

                    Label {
                        Layout.bottomMargin: 5
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Display")
                    }

                    CheckBox {
                        id: visibleLikeCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Like")
                    }
                    CheckBox {
                        id: visibleRepostCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Repost")
                    }
                    CheckBox {
                        id: visibleFollowCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Follow")
                    }
                    CheckBox {
                        id: visibleMentionCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Mention")
                    }
                    CheckBox {
                        id: visibleReplyCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Reply")
                    }
                    CheckBox {
                        id: visibleQuoteCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Quote")
                    }

                    CheckBox {
                        id: visibleLikeViaRepostCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Like via repost")
                    }
                    CheckBox {
                        id: visibleRepostViaRepostCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Repost via repost")
                    }
                    CheckBox {
                        id: visibleSubscribedPostCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Subscribed post")
                    }

                    CheckBox {
                        id: visibleReplyToUnfollowedUsersCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Reply to unfollowed users")
                    }
                    CheckBox {
                        id: visibleRepostOfOwnCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Reposts by the user")
                    }
                    CheckBox {
                        id: visibleRepostOfFollowingUsersCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Reposts of users followed")
                    }
                    CheckBox {
                        id: visibleRepostOfUnfollowingUsersCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Reposts of users you do not follow")
                    }
                    CheckBox {
                        id: visibleRepostOfMineCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Reposts of your posts")
                    }
                    CheckBox {
                        id: visibleRepostByMeCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Reposts by you")
                    }
                    CheckBox {
                        id: aggregateReactionsCheckBox
                        topPadding: 5
                        bottomPadding: 5
                        visible: false
                        font.pointSize: AdjustedValues.f10
                        text: qsTr("Aggregate reactions")
                    }
                }
            }
        }

        RowLayout {
            Button {
                Layout.alignment: Qt.AlignLeft
                flat: true
                font.pointSize: AdjustedValues.f10
                text: qsTr("Cancel")
                onClicked: columnSettingDialog.reject()
            }
            Item {
                Layout.fillWidth: true
                height: 1
            }
            Button {
                Layout.alignment: Qt.AlignRight
                font.pointSize: AdjustedValues.f10
                text: qsTr("OK")
                onClicked: {

                    columnSettingDialog.accept()
                }
            }
        }
    }
}
