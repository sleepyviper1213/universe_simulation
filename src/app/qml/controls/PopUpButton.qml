pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes
import UniverseSimulation

/// Shows what is chosen, and a menu of the choices when pressed.
ComboBox {
    id: root

    /// Shown when the pointer rests on it.
    property string help: ""

    implicitHeight: Theme.controlHeight
    leftPadding: 10
    rightPadding: 28

    HoverHandler {
        id: hover
    }
    HelpTip {
        hovered: hover.hovered && !root.popup.visible
        text: root.help
    }

    background: Rectangle {
        radius: Theme.controlRadius
        color: root.down ? Theme.controlPressed : Theme.control
        border.color: root.visualFocus ? Theme.accent : "transparent"
        border.width: 2
    }
    contentItem: Label {
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        text: root.displayText
    }
    indicator: Rectangle {
        x: root.width - width - 4
        anchors.verticalCenter: parent.verticalCenter
        width: 16
        height: 16
        radius: 4
        color: Theme.accent

        Shape {
            anchors.fill: parent
            layer.enabled: true
            layer.samples: 4

            ShapePath {
                strokeColor: "white"
                strokeWidth: 1.5
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin

                PathSvg {
                    path: "M5 6.5 L8 3.5 L11 6.5 M5 9.5 L8 12.5 L11 9.5"
                }
            }
        }
    }
    delegate: ItemDelegate {
        id: choice

        required property int index
        required property string modelData

        width: ListView.view.width
        implicitHeight: Theme.controlHeight
        leftPadding: 22
        rightPadding: 8
        topPadding: 0
        bottomPadding: 0
        highlighted: root.highlightedIndex === index

        background: Rectangle {
            radius: 5
            color: choice.highlighted ? Theme.accent : "transparent"

            Label {
                x: 6
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.text
                text: "✓"
                visible: root.currentIndex === choice.index
            }
        }
        contentItem: Label {
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            color: choice.highlighted ? "white" : Theme.text
            text: choice.modelData
        }
    }
    popup: Popup {
        y: root.height + 4
        // As wide as the longest choice needs.
        width: Math.max(root.width, 340)
        padding: 5
        font: root.font

        background: Rectangle {
            radius: 8
            color: Theme.menu
            border.color: Theme.panelBorder
        }
        contentItem: ListView {
            implicitHeight: contentHeight
            clip: true
            model: root.delegateModel
            currentIndex: root.highlightedIndex
        }
    }
}
