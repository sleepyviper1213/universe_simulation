import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// Does something at once.
AbstractButton {
    id: root

    /// Shown when the pointer rests on it.
    property string help: ""

    Layout.fillWidth: true
    implicitHeight: Theme.controlHeight
    implicitWidth: label.implicitWidth + 24
    opacity: enabled ? 1 : 0.4

    HoverHandler {
        id: hover
    }
    HelpTip {
        hovered: hover.hovered && root.enabled
        text: root.help
    }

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
