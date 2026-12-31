pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// The settings, and the figures that follow from them.
Panel {
    id: root

    required property Simulation simulation
    property real maximumHeight: Infinity

    signal hideRequested

    width: 320
    height: Math.min(implicitHeight, maximumHeight)

    padding: 0
    contentItem: ColumnLayout {
        spacing: 0

        // Stays put while the rest scrolls.
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 4

            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 12
                text: qsTr("Sandbox")
                font.bold: true
            }
            SidebarButton {
                onRight: true
                text: qsTr("Hide the sandbox")
                onClicked: root.hideRequested()
            }
        }
        ScrollView {
            id: scroll

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.bottomMargin: 10
            leftPadding: 16
            rightPadding: 16
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: scroll.availableWidth
                spacing: 0

                SettingGroup {
                    title: qsTr("Black Hole")

                    SettingSlider {
                        label: qsTr("Mass")
                        valueText: qsTr("%1 M☉").arg(value.toLocaleString(Qt.locale(), "f", 0))
                        from: 3
                        to: 1e10
                        logarithmic: true
                        value: root.simulation.mass
                        onMoved: value => root.simulation.mass = value
                    }
                    SettingSlider {
                        label: qsTr("Spin")
                        valueText: value.toLocaleString(Qt.locale(), "f", 3)
                        from: 0
                        // About the fastest that a hole fed by a disk gets (Thorne 1974).
                        to: 0.998
                        value: root.simulation.spin
                        onMoved: value => root.simulation.spin = value
                    }
                }
                SettingGroup {
                    title: qsTr("Disk")

                    SettingSlider {
                        label: qsTr("Disk radius")
                        valueText: qsTr("%1 GM/c²").arg(value.toLocaleString(Qt.locale(), "f", 1))
                        from: 8
                        to: 60
                        value: root.simulation.diskRadius
                        onMoved: value => root.simulation.diskRadius = value
                    }
                    SettingSlider {
                        label: qsTr("Disk colour")
                        valueText: qsTr("%1 K").arg(value.toLocaleString(Qt.locale(), "f", 0))
                        from: 2000
                        to: 20000
                        value: root.simulation.diskTemperature
                        onMoved: value => root.simulation.diskTemperature = value
                    }
                    SettingSlider {
                        label: qsTr("Playback speed")
                        valueText: qsTr("%1 GM/c³ per s").arg(value.toLocaleString(Qt.locale(), "f", 0))
                        from: 0
                        to: 100
                        value: root.simulation.timeRate
                        onMoved: value => root.simulation.timeRate = value
                    }
                }
                SettingGroup {
                    title: qsTr("Picture")

                    SettingSlider {
                        label: qsTr("Exposure")
                        valueText: qsTr("%1×").arg(value.toLocaleString(Qt.locale(), "f", 2))
                        from: 0.05
                        to: 20
                        logarithmic: true
                        value: root.simulation.exposure
                        onMoved: value => root.simulation.exposure = value
                    }
                    SettingSlider {
                        label: qsTr("Field of view")
                        valueText: qsTr("%1°").arg(value.toLocaleString(Qt.locale(), "f", 0))
                        from: 10
                        to: 110
                        value: root.simulation.fieldOfView
                        onMoved: value => root.simulation.fieldOfView = value
                    }
                    SettingSlider {
                        label: qsTr("Max render scale")
                        valueText: qsTr("%1×").arg(value.toLocaleString(Qt.locale(), "f", 2))
                        from: 0.25
                        to: 1
                        value: root.simulation.maxRenderScale
                        onMoved: value => root.simulation.maxRenderScale = value
                    }
                    ToggleSwitch {
                        text: qsTr("Doppler and redshift")
                        checked: root.simulation.relativisticShift
                        onToggled: root.simulation.relativisticShift = checked
                    }
                }
                SettingGroup {
                    title: qsTr("Telemetry")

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
    }
}
