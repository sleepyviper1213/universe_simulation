pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// The settings, and the figures that follow from them, over the picture.
Pane {
    id: root

    required property Simulation simulation
    property real maximumHeight: Infinity
    /// Name of the black hole picked last, until a slider is moved.
    property string chosen: ""

    width: 320
    height: Math.min(implicitHeight, maximumHeight)
    padding: 16
    palette {
        windowText: "#e8e8ea"
        text: "#e8e8ea"
        button: "#2c2c34"
        buttonText: "#e8e8ea"
        mid: "#5a5a66"
        dark: "#8a5a1c"
        brightText: "white"
    }

    background: Rectangle {
        color: "#a0101014"
        border.color: "#30ffffff"
        radius: 12
    }

    contentItem: ScrollView {
        id: scroll

        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 6

            Label {
                text: qsTr("Sandbox")
                font.bold: true
            }
            RowLayout {
                Layout.fillWidth: true

                IconButton {
                    readonly property string play: "M7 4 L20 12 L7 20 Z"
                    readonly property string pause: "M6 4 H10 V20 H6 Z M14 4 H18 V20 H14 Z"

                    Layout.fillWidth: true
                    checkable: true
                    checked: root.simulation.paused
                    iconPath: checked ? play : pause
                    text: checked ? qsTr("Resume") : qsTr("Pause")
                    onToggled: root.simulation.paused = checked
                }
                IconButton {
                    Layout.fillWidth: true
                    // A circle that turns back on itself, then the arrowhead.
                    iconPath: "M12 4 A8 8 0 1 1 5.07 8 L6.8 9 A6 6 0 1 0 12 6 Z M12 1 V9 L7 5 Z"
                    text: qsTr("Reset")
                    onClicked: {
                        root.simulation.reset();
                        root.chosen = "";
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true

                Repeater {
                    // Black holes with a measured mass, in solar masses. The
                    // spin of Cygnus X-1 is above 0.9985 (Zhao et al. 2021), so
                    // it gets the most that the slider allows. For the others
                    // it is one estimate among several (Daly 2019, Daly et al.
                    // 2024).
                    model: [
                        {
                            name: "Cygnus X-1",
                            mass: 21,
                            spin: 0.998
                        },
                        {
                            name: "Sgr A*",
                            mass: 4.3e6,
                            spin: 0.9
                        },
                        {
                            name: "M87*",
                            mass: 6.5e9,
                            spin: 0.998
                        }
                    ]

                    Button {
                        required property var modelData

                        Layout.fillWidth: true
                        text: modelData.name
                        highlighted: root.chosen === modelData.name
                        onClicked: {
                            root.simulation.mass = modelData.mass;
                            root.simulation.spin = modelData.spin;
                            root.chosen = modelData.name;
                        }
                    }
                }
            }
            SettingSlider {
                label: qsTr("Mass")
                valueText: qsTr("%1 M☉").arg(value.toLocaleString(Qt.locale(), "f", 0))
                from: 3
                to: 1e10
                logarithmic: true
                value: root.simulation.mass
                onMoved: value => {
                    root.simulation.mass = value;
                    root.chosen = "";
                }
            }
            SettingSlider {
                label: qsTr("Spin")
                valueText: value.toLocaleString(Qt.locale(), "f", 3)
                from: 0
                // About the fastest that a hole fed by a disk gets (Thorne 1974).
                to: 0.998
                value: root.simulation.spin
                onMoved: value => {
                    root.simulation.spin = value;
                    root.chosen = "";
                }
            }
            SettingSlider {
                label: qsTr("Disk radius")
                valueText: qsTr("%1 GM/c²").arg(value.toLocaleString(Qt.locale(), "f", 1))
                from: 8
                to: 60
                value: root.simulation.diskRadius
                onMoved: value => {
                    root.simulation.diskRadius = value;
                    root.chosen = "";
                }
            }
            SettingSlider {
                label: qsTr("Disk colour")
                valueText: qsTr("%1 K").arg(value.toLocaleString(Qt.locale(), "f", 0))
                from: 2000
                to: 20000
                value: root.simulation.diskTemperature
                onMoved: value => {
                    root.simulation.diskTemperature = value;
                    root.chosen = "";
                }
            }
            SettingSlider {
                label: qsTr("Time rate")
                valueText: qsTr("%1 GM/c³ per s").arg(value.toLocaleString(Qt.locale(), "f", 0))
                from: 0
                to: 100
                value: root.simulation.timeRate
                onMoved: value => {
                    root.simulation.timeRate = value;
                    root.chosen = "";
                }
            }
            SettingSlider {
                label: qsTr("Exposure")
                valueText: qsTr("%1×").arg(value.toLocaleString(Qt.locale(), "f", 2))
                from: 0.05
                to: 20
                logarithmic: true
                value: root.simulation.exposure
                onMoved: value => {
                    root.simulation.exposure = value;
                    root.chosen = "";
                }
            }
            SettingSlider {
                label: qsTr("Field of view")
                valueText: qsTr("%1°").arg(value.toLocaleString(Qt.locale(), "f", 0))
                from: 10
                to: 110
                value: root.simulation.fieldOfView
                onMoved: value => {
                    root.simulation.fieldOfView = value;
                    root.chosen = "";
                }
            }
            SettingSlider {
                label: qsTr("Max render scale")
                valueText: qsTr("%1×").arg(value.toLocaleString(Qt.locale(), "f", 2))
                from: 0.25
                to: 1
                value: root.simulation.maxRenderScale
                onMoved: value => {
                    root.simulation.maxRenderScale = value;
                    root.chosen = "";
                }
            }
            Switch {
                text: qsTr("Doppler and redshift")
                checked: root.simulation.relativisticShift
                onToggled: root.simulation.relativisticShift = checked
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                implicitHeight: 1
                color: "#30ffffff"
            }

            Label {
                text: qsTr("Telemetry")
                font.bold: true
            }
            Figure {
                label: qsTr("Render scale")
                value: root.simulation.figures.renderScale
            }
            Figure {
                label: qsTr("Frame rate")
                value: root.simulation.figures.frameRate
            }
            Figure {
                label: qsTr("Event horizon")
                value: root.simulation.figures.horizon
            }
            Figure {
                label: qsTr("Closest light orbit")
                value: root.simulation.figures.lightOrbit
            }
            Figure {
                label: qsTr("Innermost stable orbit")
                value: root.simulation.figures.isco
            }
            Figure {
                label: qsTr("Its period")
                value: root.simulation.figures.iscoPeriod
            }
            Figure {
                label: qsTr("Roche limit of a Sun-like star")
                value: root.simulation.figures.rocheLimit
            }
            Figure {
                label: qsTr("Camera distance")
                value: root.simulation.figures.cameraDistance
            }
            Figure {
                label: qsTr("Camera clock rate dτ/dt")
                value: root.simulation.figures.clockRate
            }
            Figure {
                label: qsTr("Time far away Δt")
                value: root.simulation.figures.farTime
            }
            Figure {
                label: qsTr("Time at camera Δτ")
                value: root.simulation.figures.cameraTime
            }
            Figure {
                label: qsTr("Conserved light energy")
                value: root.simulation.figures.lightEnergy
            }
            Figure {
                label: qsTr("Shadow width")
                value: root.simulation.figures.shadowWidth
            }
        }
    }
}
