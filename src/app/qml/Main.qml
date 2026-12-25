pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import UniverseSimulation

ApplicationWindow {
    id: root

    width: 1440
    height: 860
    minimumWidth: 640
    minimumHeight: 480
    visible: true
    title: qsTr("Universe Simulation")
    color: "black"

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
        visible: !panelToggle.hidden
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
        color: "#80ffffff"
        text: qsTr("Drag to orbit, scroll or pinch to zoom, Space to pause, H to hide the panel")
        visible: panel.visible
    }
}
