import QtQuick
import QtQuick.Controls.Basic
import UniverseSimulation

/// A see-through box over the picture.
Pane {
    padding: 16
    font.pixelSize: 13
    palette {
        windowText: Theme.text
        text: Theme.text
        button: Theme.control
        buttonText: Theme.text
        mid: "#5a5a66"
        dark: Theme.accent
        brightText: "white"
    }

    // Keeps the picture behind it from taking the pointer to be on it.
    HoverHandler {
        blocking: true
    }

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.panelBorder
        radius: Theme.panelRadius
    }
}
