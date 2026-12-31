import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// A name and what it stands at.
RowLayout {
    id: root

    required property string label
    required property string value

    Layout.fillWidth: true

    Label {
        Layout.fillWidth: true
        elide: Text.ElideRight
        text: root.label
    }
    Label {
        color: Theme.secondaryText
        text: root.value
    }
}
