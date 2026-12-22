import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: card
    required property string deviceId
    required property string name
    required property string type
    required property int status
    required property bool connected
    required property string lastSeen
    required property int pendingCount
    property bool current: false
    signal opened()

    // Order matches ow::Status: Offline, Online, Changed.
    readonly property color statusColor: ["#7d8590", "#2ea043", "#da3633"][status]

    color: palette.base
    radius: 6
    border.color: statusColor
    border.width: current ? 4 : 2
    Accessible.role: Accessible.Button
    Accessible.name: name + ", " + ["offline", "online", "changed"][status]
    Accessible.onPressAction: card.opened()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        Label { Layout.fillWidth: true; textFormat: Text.PlainText; text: card.name; font.bold: true; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight }
        Label { text: card.type }
        RowLayout {
            Rectangle { implicitWidth: 10; implicitHeight: 10; radius: 5; color: card.statusColor }
            Label { text: (card.status === 2 ? "Changed, " : "") + (card.connected ? "Online" : "Offline") }
        }
        Label {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: card.pendingCount > 0 ? card.pendingCount + " change(s) need review"
                                        : (card.connected ? "No alerts" : "Last seen: " + card.lastSeen)
        }
        Item { Layout.fillHeight: true }
    }
    TapHandler { onTapped: card.opened() }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
