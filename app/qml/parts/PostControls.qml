import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.singleton 1.0

import "../controls"
import "../compat"

RowLayout {
    id: postControlsLayout
    spacing: 0
    enabled: !readOnly

    property bool readOnly: false   // アイコンと数の表示のみで操作させない
    property bool isReposted: false
    property bool isLiked: false
    property bool pinned: false
    property bool threadMuted: false
    property bool quoteDetached: false
    property bool quoteIsMine: false
    property bool isBookmarked: false
    property string postUri: ""
    property string handle: ""
    property bool mine: false
    property bool logMode: false
    property var canEditPost    // 編集できるか返す関数（メニューを開いたときに判定する）
    property int repostCount: 0
    property int quoteCount: 0

    property alias replyButton: replyButton
    property alias repostButton: repostButton
    property alias repostMenuItem: repostMenuItem
    property alias quoteMenuItem: quoteMenuItem
    property alias likeButton: likeButton
    property alias bookmarkButton: bookmarkButton
    property alias pinnedImage: pinnedImage
    property alias moreButton: moreButton

    signal triggeredTranslate()
    signal triggeredCopyToClipboard()
    signal triggeredCopyPostUrlToClipboard()
    signal triggeredDeletePost()
    signal triggeredRequestReport()
    signal triggeredRequestViewLikedBy()
    signal triggeredRequestViewRepostedBy()
    signal triggeredRequestViewQuotes()
    signal triggeredRequestUpdateThreadGate()
    signal triggeredRequestEditPost()
    signal triggeredRequestPin()
    signal triggeredRequestMuteThread()
    signal triggeredRequestDetachQuote()

    function openInOhters(uri, handle){
        if(uri.length === 0 || uri.startsWith("at://") === false){
            return
        }
        var items = uri.split("/")
        var url = "https://bsky.app/profile/" + handle + "/post/" + items[items.length-1]

        Qt.openUrlExternally(url)
    }

    RowLayout {
        Layout.maximumWidth: parent.width - moreButtonLayout.width
        spacing: 10 //((parent.width - moreButtonLayout.width) === width) ? 0 : 10
        clip: true
        IconButton {
            id: replyButton
            Layout.preferredHeight: AdjustedValues.b24
            iconSource: "../images/reply.png"
            iconSize: AdjustedValues.i16
            foreground: Material.color(Material.Grey)
            flat: true
        }
        IconButton {
            id: repostButton
            Layout.preferredHeight: AdjustedValues.b24
            iconSource: "../images/repost.png"
            iconSize: AdjustedValues.i16
            foreground: isReposted ? Material.color(Material.Green) : Material.color(Material.Grey)
            flat: true
            iconText: repostCount + (quoteCount > 0 ? "+" + quoteCount : "")
            onClicked: popup.open()
            MenuEx {
                id: popup
                Action {
                    id: repostMenuItem
                    icon.source: "../images/repost.png"
                    text: qsTr("Repost")
                }
                Action {
                    id: quoteMenuItem
                    icon.source: "../images/quote.png"
                    text: qsTr("Quote")
                }
            }
            BusyIndicator {
                anchors.fill: parent
                visible: !parent.enabled && !postControlsLayout.readOnly
            }
        }
        IconButton {
            id: likeButton
            Layout.preferredHeight: AdjustedValues.b24
            iconSource: "../images/like.png"
            iconSize: AdjustedValues.i16
            foreground: isLiked ? Material.color(Material.Pink) : Material.color(Material.Grey)
            flat: true
            BusyIndicator {
                anchors.fill: parent
                visible: !parent.enabled && !postControlsLayout.readOnly
            }
        }
        Item {
            id: pinnedImage
            Layout.preferredWidth: AdjustedValues.b24
            Layout.preferredHeight: AdjustedValues.b24
            Layout.leftMargin: 5
            Layout.alignment: Qt.AlignVCenter
            Image {
                width: AdjustedValues.i16
                height: AdjustedValues.i16
                anchors.centerIn: parent
                visible: pinned
                source: "../images/pin.png"
                layer.enabled: true
                layer.effect: ColorOverlayC {
                    color: Material.foreground
                }
            }
            BusyIndicator {
                anchors.fill: parent
                visible: !parent.enabled && !postControlsLayout.readOnly
            }
        }
        Item {
            Layout.fillWidth: true
            height: 1
        }
    }
    RowLayout {
        id: moreButtonLayout
        spacing: 0
        IconButton {
            id: bookmarkButton
            Layout.preferredHeight: AdjustedValues.b24
            iconSource: "../images/bookmark.png"
            iconSize: AdjustedValues.i16
            foreground: isBookmarked ? Material.color(Material.Pink) : Material.color(Material.Grey)
            flat: true
            BusyIndicator {
                anchors.fill: parent
                visible: !parent.enabled && !postControlsLayout.readOnly
            }
        }
        IconButton {
            id: moreButton
            Layout.preferredHeight: AdjustedValues.b24
            iconSource: "../images/more.png"
            iconSize: AdjustedValues.i16
            foreground: Material.color(Material.Grey)
            flat: true
            onClicked:{
                if(mine){
                    editPostAction.enabled = canEditPost ? canEditPost() : false
                    myMorePopup.open()
                }else{
                    theirMorePopup.open()
                }
            }
            BusyIndicator {
                anchors.fill: parent
                visible: !parent.enabled && !postControlsLayout.readOnly
            }
            MenuEx {
                id: myMorePopup
                Action {
                    icon.source: "../images/translate.png"
                    text: qsTr("Translate")
                    onTriggered: triggeredTranslate()
                }
                Action {
                    icon.source: "../images/copy.png"
                    text: qsTr("Copy post text")
                    onTriggered: triggeredCopyToClipboard()
                }
                Action {
                    text: qsTr("Copy url")
                    icon.source: "../images/copy.png"
                    onTriggered: triggeredCopyPostUrlToClipboard()
                }
                Action {
                    text: qsTr("Open in Official")
                    enabled: postUri.length > 0 && handle.length > 0
                    icon.source: "../images/open_in_other.png"
                    onTriggered: openInOhters(postUri, handle)
                }
                MenuSeparator {}
                Action {
                    text: qsTr("Reposted by")
                    enabled: repostCount > 0 && !logMode
                    icon.source: "../images/repost.png"
                    onTriggered: triggeredRequestViewRepostedBy()
                }
                Action {
                    text: qsTr("Liked by")
                    enabled: likeButton.iconText > 0 && !logMode
                    icon.source: "../images/like.png"
                    onTriggered: triggeredRequestViewLikedBy()
                }
                Action {
                    text: qsTr("Quotes")
                    enabled: quoteCount > 0 && !logMode
                    icon.source: "../images/quote.png"
                    onTriggered: triggeredRequestViewQuotes()
                }
                MenuSeparator {}
                Action {
                    text: pinned ? qsTr("Unpin this post") : qsTr("Pin this post")
                    icon.source: "../images/pin.png"
                    onTriggered: triggeredRequestPin()
                }
                MenuSeparator {}
                Action {
                    text: threadMuted ? qsTr("Unmute thread") : qsTr("Mute thread")
                    icon.source: "../images/mute.png"
                    onTriggered: triggeredRequestMuteThread()
                }
                Action {
                    text: qsTr("Edit interaction settings")
                    enabled: mine
                    icon.source: "../images/thread.png"
                    onTriggered: triggeredRequestUpdateThreadGate()
                }
                MenuSeparator {}
                Action {
                    id: editPostAction
                    text: qsTr("Edit post")
                    enabled: false
                    icon.source: "../images/edit.png"
                    onTriggered: triggeredRequestEditPost()
                }
                Action {
                    text: qsTr("Delete post")
                    enabled: mine
                    icon.source: "../images/delete.png"
                    onTriggered: triggeredDeletePost()
                }
            }
            MenuEx {
                id: theirMorePopup
                width: 230
                Action {
                    icon.source: "../images/translate.png"
                    text: qsTr("Translate")
                    onTriggered: triggeredTranslate()
                }
                Action {
                    icon.source: "../images/copy.png"
                    text: qsTr("Copy post text")
                    onTriggered: triggeredCopyToClipboard()
                }
                Action {
                    text: qsTr("Copy url")
                    icon.source: "../images/copy.png"
                    onTriggered: triggeredCopyPostUrlToClipboard()
                }
                Action {
                    text: qsTr("Open in Official")
                    enabled: postUri.length > 0 && handle.length > 0
                    icon.source: "../images/open_in_other.png"
                    onTriggered: openInOhters(postUri, handle)
                }
                MenuSeparator {}
                Action {
                    text: qsTr("Reposted by")
                    enabled: repostCount > 0
                    icon.source: "../images/repost.png"
                    onTriggered: triggeredRequestViewRepostedBy()
                }
                Action {
                    text: qsTr("Liked by")
                    enabled: likeButton.iconText > 0
                    icon.source: "../images/like.png"
                    onTriggered: triggeredRequestViewLikedBy()
                }
                Action {
                    text: qsTr("Quotes")
                    enabled: quoteCount > 0
                    icon.source: "../images/quote.png"
                    onTriggered: triggeredRequestViewQuotes()
                }
                MenuSeparator {}
                Action {
                    text: pinned ? qsTr("Unpin this post") : qsTr("Pin this post")
                    icon.source: "../images/pin.png"
                    onTriggered: triggeredRequestPin()
                }
                MenuSeparator {}
                Action {
                    text: threadMuted ? qsTr("Unmute thread") : qsTr("Mute thread")
                    icon.source: "../images/mute.png"
                    onTriggered: triggeredRequestMuteThread()
                }
                Action {
                    text: quoteDetached ? qsTr("Re-attach quote") : qsTr("Detach quote")
                    icon.source: "../images/visibility_off.png"
                    enabled: quoteIsMine
                    onTriggered: triggeredRequestDetachQuote()
                }
                MenuSeparator {}
                Action {
                    text: qsTr("Report post")
                    icon.source: "../images/report.png"
                    onTriggered: triggeredRequestReport()
                }
            }
        }
    }
}
