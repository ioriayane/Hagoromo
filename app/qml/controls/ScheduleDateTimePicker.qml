import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.singleton 1.0

import "../controls"

// 予約投稿の日時(ローカル時刻)を選ぶ
ColumnLayout {
    id: root

    property int year: 2000
    property int month: 1  // 1-12
    property int day: 1
    property int hour: 0
    property int minute: 0
    // 分は5分単位で選ぶ
    readonly property int minuteStep: 5
    readonly property var value: new Date(root.year, root.month - 1, root.day, root.hour, root.minute, 0, 0)

    function setDateTime(date_time) {
        root.year = date_time.getFullYear()
        root.month = date_time.getMonth() + 1
        root.day = date_time.getDate()
        root.hour = date_time.getHours()
        root.minute = date_time.getMinutes() - (date_time.getMinutes() % root.minuteStep)
        hourSpinBox.value = root.hour
        minuteSpinBox.value = root.minute
    }
    function forceLayout() {
        calendarPicker.forceLayout()
    }

    CalendarPicker {
        id: calendarPicker
        enableSince: false
        enableUntil: false
        onDateChanged: (year, month, day) => {
                           root.year = year
                           root.month = month
                           root.day = day
                       }
    }
    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        Label {
            Layout.rightMargin: AdjustedValues.s10
            font.pointSize: AdjustedValues.f10
            text: Qt.formatDate(root.value, Qt.locale().dateFormat(Locale.ShortFormat))
        }
        SpinBox {
            id: hourSpinBox
            from: 0
            to: 23
            editable: true
            font.pointSize: AdjustedValues.f10
            onValueModified: root.hour = value
        }
        Label {
            font.pointSize: AdjustedValues.f10
            text: ":"
        }
        SpinBox {
            id: minuteSpinBox
            from: 0
            to: 60 - root.minuteStep
            stepSize: root.minuteStep
            // 入力すると5分単位にならないので矢印だけで選ぶ
            editable: false
            font.pointSize: AdjustedValues.f10
            textFromValue: (value, locale) => ("0" + value).slice(-2)
            onValueModified: root.minute = value
        }
    }
}
