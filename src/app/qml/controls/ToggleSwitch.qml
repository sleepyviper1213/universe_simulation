import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// Turns something on or off; its name is on the left, as in System Settings.
AbstractButton {
    id: root

    /// Shown when the pointer rests on it.
    property string help: ""

    checkable: true
    Layout.fillWidth: true
    implicitHeight: 28

    HoverHandler {
        id: hover
    }
    HelpTip {
        hovered: hover.hovered
        text: root.help
    }

    contentItem: RowLayout {
        Label {
            Layout.fillWidth: true
            text: root.text
        }
        Rectangle {
            implicitWidth: 38
            implicitHeight: 22
            radius: height / 2
            color: root.checked ? Theme.accent : Theme.controlPressed
            border.color: root.visualFocus ? "white" : "transparent"

            Behavior on color {
                ColorAnimation {
                    duration: 150
                }
            }

            Rectangle {
                x: root.checked ? parent.width - width - 2 : 2
                y: 2
                width: 18
                height: 18
                radius: 9
                color: "white"

                Behavior on x {
                    NumberAnimation {
                        duration: 150
                        easing.type: Easing.OutQuad
                    }
                }
            }
        }
    }
}
