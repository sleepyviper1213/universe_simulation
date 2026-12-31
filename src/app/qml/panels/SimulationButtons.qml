import QtQuick
import UniverseSimulation

/// Acts on the whole simulation.
Row {
    id: root

    required property Simulation simulation

    spacing: 4

    IconButton {
        iconPath: root.simulation.paused ? "M7 4 L20 12 L7 20 Z" : "M6 4 H10 V20 H6 Z M14 4 H18 V20 H14 Z"
        text: root.simulation.paused ? qsTr("Resume the simulation") : qsTr("Pause the simulation")
        onClicked: root.simulation.paused = !root.simulation.paused
    }
    IconButton {
        // A circle that turns back on itself, then the arrowhead.
        iconPath: "M12 4 A8 8 0 1 1 5.07 8 L6.8 9 A6 6 0 1 0 12 6 Z M12 1 V9 L7 5 Z"
        text: qsTr("Reset everything")
        onClicked: root.simulation.reset()
    }
}
