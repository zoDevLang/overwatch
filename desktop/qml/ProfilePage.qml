import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string deviceId: ""
    property var info: ({})
    signal closed()

    function reload() { info = backend.device(deviceId) }
    onDeviceIdChanged: { reload(); tabs.currentIndex = 0 }
    Connections { target: backend; function onChanged() { root.reload() } }

    RowLayout {
        Button { text: "Back (Esc)"; onClicked: root.closed() }
        TextField { id: nameField; Layout.fillWidth: true; maximumLength: 100; text: root.info.name || ""; Accessible.name: "Device name" }
        Button { text: "Rename"; onClicked: backend.rename(root.deviceId, nameField.text) }
    }

    TabBar {
        id: tabs
        Layout.fillWidth: true
        Repeater {
            model: ["Overview", "Hardware", "Software", "Storage", "Files", "Changes", "Activity"]
            delegate: TabButton { required property string modelData; text: modelData }
        }
    }

    Label {
        visible: tabs.currentIndex === 0
        textFormat: Text.PlainText
        text: "Device ID: " + root.info.deviceId + "\nType: " + root.info.type + "\nOS: " + root.info.os
              + "\nConnection: " + (root.info.connected ? "Online" : "Offline (power state unknown)")
              + "\nLast connection: " + root.info.lastSeen + "\nRegistered: " + root.info.registered
    }

    ListView {
        visible: tabs.currentIndex === 5
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 8
        model: root.info.changes || []
        delegate: RowLayout {
            required property var modelData
            width: ListView.view.width
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: modelData.property + ": " + modelData.previous + " → " + modelData.current
            }
            Label { visible: modelData.acknowledged; text: "Acknowledged" }
            Button {
                visible: !modelData.acknowledged
                text: "Acknowledge"
                onClicked: backend.acknowledge(root.deviceId, modelData.changeId)
            }
        }
    }

    Label {
        visible: tabs.currentIndex !== 0 && tabs.currentIndex !== 5
        text: "Not collected yet. This section needs the device agent."
    }

    Item { Layout.fillHeight: true; visible: tabs.currentIndex !== 5 }
}
