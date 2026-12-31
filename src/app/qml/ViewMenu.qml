import Qt.labs.platform
import UniverseSimulation

/// The menu bar at the top of the screen. Whatever a button in the window does
/// is here too, as buttons can be hidden.
MenuBar {
    id: root

    required property Simulation simulation
    required property bool probeShown
    required property bool sandboxShown

    signal probeToggled
    signal sandboxToggled

    Menu {
        title: qsTr("Simulation")

        // Space does this too, but a menu would take it from the controls.
        MenuItem {
            text: root.simulation.paused ? qsTr("Resume") : qsTr("Pause")
            onTriggered: root.simulation.paused = !root.simulation.paused
        }
        MenuItem {
            text: qsTr("Reset Everything")
            onTriggered: root.simulation.reset()
        }
    }
    Menu {
        title: qsTr("View")

        // On a Mac, Ctrl stands for Command and Meta for Control.
        MenuItem {
            text: root.probeShown ? qsTr("Hide Probe") : qsTr("Show Probe")
            shortcut: "Ctrl+Meta+S"
            onTriggered: root.probeToggled()
        }
        MenuItem {
            text: root.sandboxShown ? qsTr("Hide Sandbox") : qsTr("Show Sandbox")
            shortcut: "Ctrl+Alt+I"
            onTriggered: root.sandboxToggled()
        }
    }
}
