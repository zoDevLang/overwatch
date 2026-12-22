import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: page
    contentWidth: availableWidth

    ColumnLayout {
        width: page.availableWidth
        spacing: 10

        Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 20; text: "Connect to an OVERWATCH server" }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "Your phone or computer must be on the same network as the server."
        }

        Button { text: "Find servers on this network"; onClicked: backend.discover() }
        Repeater {
            model: backend.servers
            delegate: Button {
                required property var modelData
                Layout.fillWidth: true
                text: modelData.host + ":" + modelData.port + "  " + modelData.name
                onClicked: { address.text = "https://" + modelData.host + ":" + modelData.port; fingerprint.text = modelData.fingerprint }
            }
        }

        TextField { id: address; Layout.fillWidth: true; placeholderText: "https://192.168.1.10:8440"; inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText; Accessible.name: "Server address" }
        TextField { id: fingerprint; Layout.fillWidth: true; placeholderText: "Server fingerprint"; inputMethodHints: Qt.ImhNoPredictiveText; Accessible.name: "Server fingerprint" }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "Compare the fingerprint with the one the server printed when it started. If they differ, do not connect."
        }
        TextField { id: token; Layout.fillWidth: true; placeholderText: "Admin token"; echoMode: TextInput.Password; Accessible.name: "Admin token" }
        Button { text: "Connect"; highlighted: true; onClicked: backend.connectToServer(address.text, fingerprint.text, token.text) }
        Button { text: "Use demo data instead"; onClicked: backend.useDemo() }
    }
}
