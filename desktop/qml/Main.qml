import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1200
    height: 760
    readonly property bool android: Qt.platform.os === "android"
    readonly property bool compact: width < 720
    minimumWidth: android ? 0 : 360
    minimumHeight: android ? 0 : 480
    visible: true
    title: "OVERWATCH"

    property bool dark: true
    property string page: "devices"
    property string selectedId: ""
    readonly property color fg: dark ? "#e6e8eb" : "#1b1f24"
    readonly property color muted: dark ? "#9099a4" : "#5b6470"
    readonly property color panel: dark ? "#1b1f25" : "#ffffff"

    color: dark ? "#12151a" : "#f1f3f5"
    palette.window: color
    palette.windowText: fg
    palette.base: panel
    palette.text: fg
    palette.button: panel
    palette.buttonText: fg

    function toggleFullScreen() {
        visibility = visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
    }
    function show(name) {
        page = name
        selectedId = ""
    }

    footer: TabBar {
        visible: win.compact
        currentIndex: ["devices", "alerts", "settings"].indexOf(win.page)
        TabButton { text: "Devices"; onClicked: win.show("devices") }
        TabButton { text: "Alerts (" + backend.pending.length + ")"; onClicked: win.show("alerts") }
        TabButton { text: "Settings"; onClicked: win.show("settings") }
    }

    Shortcut { sequence: "F11"; onActivated: win.toggleFullScreen() }
    Shortcut { sequence: "Ctrl+F"; onActivated: { win.show("devices"); search.forceActiveFocus() } }
    Shortcut { sequence: "Escape"; onActivated: win.selectedId = "" }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            visible: !win.compact
            Layout.preferredWidth: 190
            Layout.fillHeight: true
            color: win.panel

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                Label { text: "OVERWATCH"; font.pixelSize: 18; font.bold: true; font.letterSpacing: 2 }
                ComboBox {
                    Layout.fillWidth: true
                    Accessible.name: "Workspace"
                    model: backend.workspaces
                    enabled: count > 0
                    onActivated: { win.selectedId = ""; backend.setWorkspace(currentText); group.currentIndex = 0 }
                }
                Button { Layout.fillWidth: true; text: "Devices"; highlighted: win.page === "devices"; onClicked: win.show("devices") }
                Button { Layout.fillWidth: true; text: "Alerts and changes (" + backend.pending.length + ")"; highlighted: win.page === "alerts"; onClicked: win.show("alerts") }
                Button { Layout.fillWidth: true; text: "Settings"; highlighted: win.page === "settings"; onClicked: win.show("settings") }
                Item { Layout.fillHeight: true }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: win.muted
                    text: "Not signed in. Accounts and permissions are not implemented yet."
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            spacing: 12

            ComboBox {
                visible: win.compact && (backend.demo || backend.live)
                Layout.fillWidth: true
                Accessible.name: "Workspace"
                model: backend.workspaces
                enabled: count > 0
                onActivated: { win.selectedId = ""; backend.setWorkspace(currentText); group.currentIndex = 0 }
            }

            Rectangle {
                visible: backend.demo
                Layout.fillWidth: true
                implicitHeight: 30
                color: "#8a5a00"
                Label { anchors.centerIn: parent; color: "white"; text: "DEMONSTRATION DATA - these devices are not real. Edits are not saved." }
            }

            Rectangle {
                visible: backend.error !== ""
                Layout.fillWidth: true
                implicitHeight: errorText.implicitHeight + 12
                color: "#8b1a1a"
                Label { id: errorText; anchors.fill: parent; anchors.margins: 6; wrapMode: Text.WordWrap; color: "white"; textFormat: Text.PlainText; text: backend.error }
            }

            ConnectPage {
                visible: !backend.demo && !backend.live
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            ProfilePage {
                visible: win.selectedId !== ""
                Layout.fillWidth: true
                Layout.fillHeight: true
                deviceId: win.selectedId
                onClosed: win.selectedId = ""
            }

            StackLayout {
                visible: win.selectedId === "" && (backend.demo || backend.live)
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: ["devices", "alerts", "settings"].indexOf(win.page)

                ColumnLayout {
                    spacing: 12
                    RowLayout {
                        spacing: 24
                        Repeater {
                            model: [["Total", "total"], ["Online", "online"], ["Offline", "offline"], ["Changed", "changed"]]
                            delegate: Label {
                                required property var modelData
                                text: modelData[0] + ": " + backend.counts[modelData[1]]
                                font.pixelSize: 16
                            }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: win.compact ? 1 : 3
                        TextField {
                            id: search
                            Layout.fillWidth: true
                            placeholderText: "Search devices (Ctrl+F)"
                            onTextChanged: backend.setQuery(text)
                        }
                        ComboBox {
                            model: ["Any status", "Offline", "Online", "Changed"]
                            Accessible.name: "Status filter"
                            onActivated: backend.setStatusFilter(currentIndex - 1)
                        }
                        ComboBox {
                            id: group
                            model: backend.groups
                            Accessible.name: "Device group"
                            onActivated: backend.setGroup(currentText)
                        }
                    }
                    GridView {
                        id: grid
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        activeFocusOnTab: true
                        keyNavigationEnabled: true
                        model: backend
                        cellWidth: width / Math.max(1, Math.floor(width / 280))
                        cellHeight: 140
                        delegate: DeviceCard {
                            width: grid.cellWidth - 10
                            height: grid.cellHeight - 10
                            current: GridView.isCurrentItem && grid.activeFocus
                            onOpened: win.selectedId = deviceId
                        }
                        Keys.onReturnPressed: if (currentItem) win.selectedId = currentItem.deviceId
                        Label {
                            anchors.centerIn: parent
                            width: parent.width - 40
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            visible: grid.count === 0
                            color: win.muted
                            text: backend.demo ? "No devices match these filters."
                                               : "No devices yet. Create a pairing code in Settings. Agent pairing is not available yet."
                        }
                    }
                }

                ListView {
                    clip: true
                    spacing: 8
                    model: backend.pending
                    delegate: RowLayout {
                        required property var modelData
                        width: ListView.view.width
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                            text: modelData.name + "\n" + modelData.category + " - " + modelData.property + ": "
                                  + modelData.previous + " → " + modelData.current
                        }
                        Button { text: "Open"; onClicked: win.selectedId = modelData.deviceId }
                        Button { text: "Acknowledge"; onClicked: backend.acknowledge(modelData.deviceId, modelData.changeId) }
                    }
                    Label { anchors.centerIn: parent; visible: parent.count === 0; text: "No changes waiting for review." }
                }

                ColumnLayout {
                    Label { text: "Settings"; font.pixelSize: 20 }
                    Switch { text: "Dark mode"; checked: win.dark; onToggled: win.dark = checked }
                    Button { visible: !win.android; text: "Toggle full screen (F11)"; onClicked: win.toggleFullScreen() }
                    Button { visible: backend.live; text: "Create pairing code"; onClicked: backend.newPairingCode() }
                    Label {
                        id: codeLabel
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                    }
                    Connections {
                        target: backend
                        function onPairingCode(code) {
                            codeLabel.text = "Pairing code: " + code + "\nValid for 10 minutes, single use. The agent that uses it is not built yet."
                        }
                    }
                    Button { visible: backend.live || backend.demo; text: backend.live ? "Disconnect from server" : "Leave demo"; onClicked: backend.disconnectServer() }
                    Item { Layout.fillHeight: true }
                }
            }
        }
    }
}
