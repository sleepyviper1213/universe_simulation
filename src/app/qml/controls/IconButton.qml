import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes
import UniverseSimulation

/// A button as in the toolbar of a macOS app: only an icon, until the pointer
/// is over it. Its text is a tooltip.
Button {
    id: root

    /// Outline of the icon as SVG path data, on a grid of 24 by 24.
    required property string iconPath
    property real size: 28

    padding: 0
    hoverEnabled: true

    ToolTip.delay: 500
    ToolTip.text: text
    ToolTip.visible: hovered

    background: Rectangle {
        implicitWidth: root.size * 1.3
        implicitHeight: root.size
        radius: Theme.controlRadius
        color: root.down ? Theme.controlPressed : root.hovered ? Theme.control : "transparent"
        border.color: root.visualFocus ? Theme.accent : "transparent"
        border.width: 2
    }
    contentItem: Item {
        opacity: root.hovered || root.down ? 1 : 0.8

        Shape {
            id: icon

            anchors.centerIn: parent
            width: 20
            height: 20
            // Smooths the edges, which shapes do not do by themselves.
            layer.enabled: true
            layer.samples: 4

            ShapePath {
                fillColor: Theme.text
                strokeColor: "transparent"
                scale: Qt.size(icon.width / 24, icon.height / 24)

                PathSvg {
                    path: root.iconPath
                }
            }
        }
    }
}
