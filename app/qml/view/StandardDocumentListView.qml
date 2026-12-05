import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import QtQuick.Controls.Material 2.15

import tech.relog.hagoromo.singleton 1.0

import "../parts"
import "../controls"

// Standard.siteのドキュメントの一覧
ScrollView {
    id: documentListView
    ScrollBar.vertical.policy: ScrollBar.AlwaysOn
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    clip: true

    property string hoveredLink: ""

    property alias listView: rootListView
    property alias model: rootListView.model

    signal requestViewDocument(string uri, string permalink)

    signal scrollPositionChanged(bool top)

    ListView {
        id: rootListView
        anchors.fill: parent
        anchors.rightMargin: parent.ScrollBar.vertical.width
        spacing: 5
        maximumFlickVelocity: AdjustedValues.maximumFlickVelocity

        onAtYBeginningChanged: scrollPositionChanged(atYBeginning)
        onMovementStarted: scrollPositionChanged(atYBeginning)
        onMovementEnded: {
            if(atYEnd){
                documentListView.model.getNext()
            }
        }

        header: ItemDelegate {
            width: rootListView.width
            height: AdjustedValues.h24
            display: AbstractButton.IconOnly
            icon.source: rootListView.model.running ? "" : "../images/expand_less.png"
            onClicked: rootListView.model.getLatest()

            BusyIndicator {
                anchors.centerIn: parent
                width: AdjustedValues.i24
                height: AdjustedValues.i24
                visible: rootListView.model.running
            }
        }
        footer: ColumnLayout {
            width: rootListView.width
            BusyIndicator {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: AdjustedValues.i24
                Layout.preferredHeight: AdjustedValues.i24
                visible: rootListView.model.running && rootListView.count > 0
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 10
                visible: !rootListView.model.running && rootListView.count === 0
                font.pointSize: AdjustedValues.f8
                color: Material.color(Material.Grey)
                text: qsTr("No documents")
            }
        }

        delegate: StandardDocumentDelegate {
            layoutWidth: rootListView.width

            title: model.title
            publicationName: model.publicationName
            publicationIcon: model.publicationIcon
            publishedAt: model.publishedAt
            updatedAt: model.updatedAt
            preview: model.preview
            coverImage: model.coverImage
            labels: model.labels

            onClicked: (mouse) => documentListView.requestViewDocument(model.uri, model.permalink)
            onHoveredChanged: {
                if(hovered){
                    documentListView.hoveredLink = model.permalink
                }else{
                    documentListView.hoveredLink = ""
                }
            }
        }
    }
}
