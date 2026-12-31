pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// A few choices side by side, of which one is lit.
Rectangle {
    id: root

    required property list<string> labels
    /// The one that is lit; -1 for none.
    property int current: -1
    /// Those that cannot be picked now.
    property list<int> disabled: []
    /// For each, what is shown when the pointer rests on it.
    property list<string> helps: []

    signal picked(index: int)

    Layout.fillWidth: true
    Layout.minimumWidth: 0
    Layout.preferredWidth: 1
    implicitHeight: Theme.controlHeight
    radius: Theme.controlRadius
    color: Theme.groove

    // Not on the buttons, as those that are disabled need explaining most.
    HoverHandler {
        id: hover

        readonly property int index: Math.max(0, Math.min(root.labels.length - 1, Math.floor(point.position.x * root.labels.length / root.width)))
    }
    HelpTip {
        hovered: hover.hovered
        spot: Qt.rect(hover.index * root.width / root.labels.length, 0, root.width / root.labels.length, root.height)
        text: root.helps[hover.index] ?? ""
    }

    // The lit one slides from choice to choice.
    Rectangle {
        x: 1 + Math.max(0, root.current) * (root.width - 2) / root.labels.length
        y: 1
        width: (root.width - 2) / root.labels.length
        height: root.height - 2
        radius: Theme.controlRadius - 1
        color: Theme.selected
        visible: root.current >= 0

        Behavior on x {
            NumberAnimation {
                duration: 150
                easing.type: Easing.OutQuad
            }
        }
    }
    Row {
        x: 1
        height: parent.height

        Repeater {
            model: root.labels

            AbstractButton {
                id: segment

                required property int index
                required property string modelData

                width: (root.width - 2) / root.labels.length
                height: parent.height
                enabled: !root.disabled.includes(index)
                opacity: enabled ? down ? 0.7 : 1 : 0.35
                text: modelData
                onClicked: root.picked(index)

                contentItem: Label {
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    font.pixelSize: 12
                    text: segment.text
                }
            }
        }
    }
}
