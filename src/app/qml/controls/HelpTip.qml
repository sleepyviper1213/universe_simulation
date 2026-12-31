import QtQuick
import QtQuick.Controls.Basic
import UniverseSimulation

/// Explains what the pointer rests on. It goes below that, or above where there
/// is no room, and never over it: that would take the pointer away.
ToolTip {
    id: root

    /// Whether the pointer is there.
    required property bool hovered
    /// What it explains, in the coordinates of the parent.
    property rect spot: Qt.rect(0, 0, parent?.width ?? 0, parent?.height ?? 0)

    function place(): void {
        if (!parent)
            return;
        const below = spot.y + spot.height + 6;
        const room = parent.Window.height - parent.mapToItem(null, 0, below).y - 6;
        x = spot.x + (spot.width - width) / 2;
        y = room < height ? spot.y - height - 6 : below;
    }

    visible: hovered && text !== ""
    delay: 500
    margins: 6
    padding: 8
    // Longer texts wrap.
    contentWidth: Math.min(280, body.implicitWidth)
    onAboutToShow: place()
    onSpotChanged: place()
    onWidthChanged: place()
    onHeightChanged: place()

    background: Rectangle {
        radius: Theme.controlRadius
        color: Theme.menu
        border.color: Theme.panelBorder
    }
    contentItem: Label {
        id: body

        font.pixelSize: 12
        wrapMode: Text.Wrap
        color: Theme.text
        text: root.text
    }
}
