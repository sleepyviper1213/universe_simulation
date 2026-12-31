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
                        help: qsTr("Mass of the hole, in Suns. All sizes and times grow with it; the picture stays the same, as the camera keeps its distance in GM/c².")
                        valueText: qsTr("%1 M☉").arg(value.toLocaleString(Qt.locale(), "f", 0))
                        from: 3
                        to: 1e10
                        logarithmic: true
                        value: root.simulation.mass
                        onMoved: value => root.simulation.mass = value
                    }
                    SettingSlider {
                        label: qsTr("Spin")
                        help: qsTr("How fast the hole rotates: 0 is not at all, 1 the limit. Spin drags space along, and lets the disk reach closer in.")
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
                        help: qsTr("Outer edge of the disk of hot gas. GM/c² is half a Schwarzschild radius.")
                        valueText: qsTr("%1 GM/c²").arg(value.toLocaleString(Qt.locale(), "f", 1))
                        from: 8
                        to: 60
                        value: root.simulation.diskRadius
                        onMoved: value => root.simulation.diskRadius = value
                    }
                    SettingSlider {
                        label: qsTr("Disk colour")
                        help: qsTr("Temperature of the hottest gas. Hotter is bluer. It changes the colour only, not the brightness.")
                        valueText: qsTr("%1 K").arg(value.toLocaleString(Qt.locale(), "f", 0))
                        from: 2000
                        to: 20000
                        value: root.simulation.diskTemperature
                        onMoved: value => root.simulation.diskTemperature = value
                    }
                    SettingSlider {
                        label: qsTr("Playback speed")
                        help: qsTr("How much time far away passes for each second you watch. Time dilation stays the same, as it compares two clocks.")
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
                        help: qsTr("How bright the picture is, as on a camera.")
                        valueText: qsTr("%1×").arg(value.toLocaleString(Qt.locale(), "f", 2))
                        from: 0.05
                        to: 20
                        logarithmic: true
                        value: root.simulation.exposure
                        onMoved: value => root.simulation.exposure = value
                    }
                    SettingSlider {
                        label: qsTr("Field of view")
                        help: qsTr("How wide the camera sees. A smaller angle magnifies.")
                        valueText: qsTr("%1°").arg(value.toLocaleString(Qt.locale(), "f", 0))
                        from: 10
                        to: 110
                        value: root.simulation.fieldOfView
                        onMoved: value => root.simulation.fieldOfView = value
                    }
                    SettingSlider {
                        label: qsTr("Max render scale")
                        help: qsTr("The most detail to draw. The program goes below this by itself to stay smooth.")
                        valueText: qsTr("%1×").arg(value.toLocaleString(Qt.locale(), "f", 2))
                        from: 0.25
                        to: 1
                        value: root.simulation.maxRenderScale
                        onMoved: value => root.simulation.maxRenderScale = value
                    }
                    ToggleSwitch {
                        text: qsTr("Doppler and redshift")
                        help: qsTr("Whether motion and gravity change the colour and brightness of the disk. The side that comes towards you is bluer and brighter.")
                        checked: root.simulation.relativisticShift
                        onToggled: root.simulation.relativisticShift = checked
                    }
                }
                SettingGroup {
                    title: qsTr("Telemetry")

                    Figure {
                        label: qsTr("Render scale")
                        help: qsTr("Resolution of the picture now, as a part of the full one. It adapts to keep the motion smooth.")
                        value: root.simulation.figures.renderScale
                    }
                    Figure {
                        label: qsTr("Frame rate")
                        help: qsTr("Pictures drawn per second.")
                        value: root.simulation.figures.frameRate
                    }
                    Figure {
                        label: qsTr("Event horizon")
                        help: qsTr("Radius of the horizon. Nothing gets out from inside it, not even light.")
                        value: root.simulation.figures.horizon
                    }
                    Figure {
                        label: qsTr("Closest light orbit")
                        help: qsTr("Where light can circle the hole, going the way the disk turns. The orbit is not stable.")
                        value: root.simulation.figures.lightOrbit
                    }
                    Figure {
                        label: qsTr("Innermost stable orbit")
                        help: qsTr("The ISCO. Closer in, a small push is enough to make an orbiting body fall in. The disk ends here.")
                        value: root.simulation.figures.isco
                    }
                    Figure {
                        label: qsTr("Its period")
                        help: qsTr("Time of one turn on the innermost stable orbit, on a clock far away.")
                        value: root.simulation.figures.iscoPeriod
                    }
                    Figure {
                        label: qsTr("Roche limit of a Sun-like star")
                        help: qsTr("Closer than this, the tides of the hole pull a star like the Sun apart.")
                        value: root.simulation.figures.rocheLimit
                    }
                    Figure {
                        label: qsTr("Camera distance")
                        help: qsTr("From the centre of the hole to the camera. Scroll or pinch to change it.")
                        value: root.simulation.figures.cameraDistance
                    }
                    Figure {
                        label: qsTr("Camera clock rate dτ/dt")
                        help: qsTr("How fast a clock at the camera runs, next to one far away. Below 1 it is slower.")
                        value: root.simulation.figures.clockRate
                    }
                    Figure {
                        label: qsTr("Time far away Δt")
                        help: qsTr("Time since the start, on a clock far from the hole.")
                        value: root.simulation.figures.farTime
                    }
                    Figure {
                        label: qsTr("Time at camera Δτ")
                        help: qsTr("Time since the start, on a clock at the camera. It falls behind the one far away.")
                        value: root.simulation.figures.cameraTime
                    }
                    Figure {
                        label: qsTr("Conserved light energy")
                        help: qsTr("A check of the calculation: the energy of light must stay at 1 along its way. The second number is the error.")
                        value: root.simulation.figures.lightEnergy
                    }
                    Figure {
                        label: qsTr("Shadow width")
                        help: qsTr("Angle that the dark shape of the hole covers, seen from the camera.")
                        value: root.simulation.figures.shadowWidth
                    }
                }
            }
        }
    }
}
