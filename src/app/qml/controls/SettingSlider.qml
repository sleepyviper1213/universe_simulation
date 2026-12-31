import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// A slider with its name and value above it.
ColumnLayout {
    id: root

    required property string label
    required property string valueText
    required property real value
    required property real from
    required property real to
    /// Whether equal distances multiply the value instead of adding to it.
    property bool logarithmic: false
    /// Shown when the pointer rests on it.
    property string help: ""

    /// The user moved the slider to \a value.
    signal moved(value: real)

    Layout.fillWidth: true
    spacing: 0

    HoverHandler {
        id: hover
    }
    HelpTip {
        hovered: hover.hovered
        text: root.help
    }
    Figure {
        label: root.label
        value: root.valueText
    }
    Slider {
        id: slider

        Layout.fillWidth: true
        implicitHeight: 20
        value: root.logarithmic ? Math.log(root.value / root.from) / Math.log(root.to / root.from) : (root.value - root.from) / (root.to - root.from)
        onMoved: root.moved(root.logarithmic ? root.from * Math.pow(root.to / root.from, value) : root.from + (root.to - root.from) * value)

        background: Rectangle {
            x: slider.leftPadding
            y: slider.topPadding + (slider.availableHeight - height) / 2
            width: slider.availableWidth
            height: 4
            radius: 2
            color: Theme.control

            Rectangle {
                width: slider.visualPosition * parent.width
                height: parent.height
                radius: parent.radius
                color: Theme.accent
            }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
            y: slider.topPadding + (slider.availableHeight - height) / 2
            width: 18
            height: 18
            radius: 9
            color: slider.pressed ? "#e4e4e6" : "white"
            border.color: "#40000000"
        }
    }
}
