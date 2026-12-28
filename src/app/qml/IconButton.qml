import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes

/// A button that shows an icon, and its text only as a tooltip.
Button {
    id: root

    /// Outline of the icon as SVG path data, on a grid of 24 by 24.
    required property string iconPath

    ToolTip.delay: 500
    ToolTip.text: text
    ToolTip.visible: hovered

    contentItem: Item {
        implicitWidth: 24
        implicitHeight: 24

        Shape {
            anchors.centerIn: parent
            width: 24
            height: 24
            // Smooths the edges, which shapes do not do by themselves.
            layer.enabled: true
            layer.samples: 4

            ShapePath {
                fillColor: root.checked || root.highlighted ? root.palette.brightText : root.palette.buttonText
                strokeColor: "transparent"

                PathSvg {
                    path: root.iconPath
                }
            }
        }
    }
}
