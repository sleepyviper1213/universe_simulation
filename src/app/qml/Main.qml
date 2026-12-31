pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import UniverseSimulation

ApplicationWindow {
    id: root

    width: 1440
    height: 860
    // Room for one of the panels.
    minimumWidth: 640
    minimumHeight: 600
    visible: true
    title: qsTr("Universe Simulation")
    color: "black"

    /// Whether both panels fit side by side.
    readonly property bool roomy: width >= 928
    property bool probeShown: true
    property bool sandboxShown: true
    /// What was put away for want of room, and comes back with it.
    property bool probeTucked: false
    property bool sandboxTucked: false

    function toggleProbe() {
        probeShown = !probeShown;
        probeTucked = false;
        if (probeShown && sandboxShown && !roomy) {
            sandboxShown = false;
            sandboxTucked = true;
        }
    }

    function toggleSandbox() {
        sandboxShown = !sandboxShown;
        sandboxTucked = false;
        if (probeShown && sandboxShown && !roomy) {
            probeShown = false;
            probeTucked = true;
        }
    }

    onRoomyChanged: {
        if (roomy) {
            probeShown = probeShown || probeTucked;
            sandboxShown = sandboxShown || sandboxTucked;
            probeTucked = false;
            sandboxTucked = false;
        } else if (probeShown && sandboxShown) {
            sandboxShown = false;
            sandboxTucked = true;
        }
    }

    ViewMenu {
        simulation: universe
        probeShown: root.probeShown
        sandboxShown: root.sandboxShown
        onProbeToggled: root.toggleProbe()
        onSandboxToggled: root.toggleSandbox()
    }

    Simulation {
        id: universe
    }

    BlackHoleView {
        anchors.fill: parent
        simulation: universe
        onFailed: reason => {
            failure.text = qsTr("Cannot draw: %1").arg(reason);
        }

        DragHandler {
            target: null
            onTranslationChanged: delta => universe.orbit(delta.x, delta.y)
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            target: null
            onWheel: event => {
                // Trackpads report points; mouse wheels only an angle.
                const amount = event.pixelDelta.y !== 0 ? event.pixelDelta.y : event.angleDelta.y;
                universe.zoom(Math.exp(-0.002 * amount));
            }
        }

        PinchHandler {
            target: null
            onScaleChanged: delta => universe.zoom(1 / delta)
        }
    }

    Label {
        id: failure

        anchors.centerIn: parent
        width: parent.width / 2
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: "white"
        visible: text !== ""
    }

    ControlPanel {
        id: panel

        anchors {
            top: parent.top
            right: parent.right
            margins: 16
        }
        maximumHeight: parent.height - 32
        simulation: universe
        visible: !panelToggle.hidden && root.sandboxShown
        onHideRequested: root.toggleSandbox()
    }

    // Stands in for the sandbox, to bring it back.
    Panel {
        anchors {
            top: parent.top
            right: parent.right
            margins: 16
        }
        padding: 4
        visible: !panelToggle.hidden && !root.sandboxShown

        contentItem: SidebarButton {
            onRight: true
            text: qsTr("Show the sandbox")
            onClicked: root.toggleSandbox()
        }
    }

    ProbeCard {
        anchors {
            top: parent.top
            left: parent.left
            margins: 16
        }
        // Above the line of help.
        maximumHeight: parent.height - 64
        simulation: universe
        visible: !panelToggle.hidden && root.probeShown
        onHideRequested: root.toggleProbe()
    }

    // Stands in for the card, with its buttons where they were.
    Panel {
        anchors {
            top: parent.top
            left: parent.left
            margins: 16
        }
        padding: 4
        visible: !panelToggle.hidden && !root.probeShown

        contentItem: Row {
            spacing: 4

            SidebarButton {
                text: qsTr("Show the probe")
                onClicked: root.toggleProbe()
            }
            SimulationButtons {
                simulation: universe
            }
        }
    }

    Shortcut {
        id: panelToggle

        property bool hidden: false

        sequence: "H"
        onActivated: hidden = !hidden
    }

    Shortcut {
        sequence: "Space"
        onActivated: universe.paused = !universe.paused
    }

    Label {
        anchors {
            left: parent.left
            bottom: parent.bottom
            margins: 16
        }
        // Beside the sandbox, where the window is narrow.
        width: Math.min(implicitWidth, parent.width - 32 - (root.sandboxShown ? panel.width + 16 : 0))
        wrapMode: Text.Wrap
        color: "#80ffffff"
        text: qsTr("Drag to orbit, scroll or pinch to zoom, Space to pause, H to hide the panels")
        visible: !panelToggle.hidden
    }
}
