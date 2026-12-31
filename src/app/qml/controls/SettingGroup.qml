import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// Settings that belong together, under a title that folds them away.
ColumnLayout {
    id: root

    required property string title
    property bool expanded: true
    default property alias entries: column.data

    Layout.fillWidth: true
    spacing: 2

    AbstractButton {
        id: header

        Layout.fillWidth: true
        implicitHeight: 24
        hoverEnabled: true
        text: root.title
        Accessible.name: root.expanded ? qsTr("Fold %1").arg(root.title) : qsTr("Unfold %1").arg(root.title)
        onClicked: root.expanded = !root.expanded

        HelpTip {
            hovered: header.hovered
            text: header.Accessible.name
        }

        background: Rectangle {
            radius: Theme.controlRadius
            color: "transparent"
            border.color: header.visualFocus ? Theme.accent : "transparent"
            border.width: 2
        }
        contentItem: RowLayout {
            Label {
                Layout.fillWidth: true
                font.pixelSize: 11
                font.bold: true
                color: Theme.secondaryText
                text: header.text
            }
            Label {
                font.pixelSize: 15
                color: header.hovered ? Theme.text : Theme.secondaryText
                text: "›"
                rotation: root.expanded ? 90 : 0

                Behavior on rotation {
                    NumberAnimation {
                        duration: 150
                    }
                }
            }
        }
    }
    ColumnLayout {
        id: column

        Layout.fillWidth: true
        Layout.bottomMargin: 6
        spacing: 6
        visible: root.expanded
    }
}
