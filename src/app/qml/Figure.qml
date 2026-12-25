import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

/// A name and what it stands at.
RowLayout {
    id: root

    required property string label
    required property string value

    Layout.fillWidth: true

    Label {
        Layout.fillWidth: true
        opacity: 0.7
        text: root.label
    }
    Label {
        text: root.value
    }
}
