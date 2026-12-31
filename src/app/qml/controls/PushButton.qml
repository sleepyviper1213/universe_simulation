import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// Does something at once.
AbstractButton {
    id: root

    Layout.fillWidth: true
    implicitHeight: Theme.controlHeight
    implicitWidth: label.implicitWidth + 24
    opacity: enabled ? 1 : 0.4

    background: Rectangle {
        radius: Theme.controlRadius
        color: root.down ? Theme.controlPressed : Theme.control
        border.color: root.visualFocus ? Theme.accent : "transparent"
        border.width: 2
    }
    contentItem: Label {
        id: label

        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: root.text
    }
}
