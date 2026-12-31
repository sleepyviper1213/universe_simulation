pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import UniverseSimulation

/// The probe: a map of where it is, what it measures, and what can be done with
/// it.
Panel {
    id: root

    required property Simulation simulation
    property real maximumHeight: Infinity

    signal hideRequested

    /// Black holes with a measured mass, in solar masses. The spin of Cygnus X-1
    /// is above 0.9985 (Zhao et al. 2021), so it gets the most that the slider
    /// allows. GW150914 is what two merging holes left behind (Abbott et al.
    /// 2016). For the others the spin is one estimate among several (Daly 2019,
    /// Daly et al. 2024).
    readonly property var holes: [
        {
            name: "Cygnus X-1",
            mass: 21.2,
            spin: 0.998
        },
        {
            name: "GW150914",
            mass: 62,
            spin: 0.67
        },
        {
            name: "Sagittarius A*",
            mass: 4.3e6,
            spin: 0.9
        },
        {
            name: "M87*",
            mass: 6.5e9,
            spin: 0.998
        }
    ]
    readonly property list<int> sources: [280, 500, 650]

    /// Which of the buttons let go of the probe last.
    property int released: 1

    width: 560
    height: Math.min(implicitHeight, maximumHeight)
    padding: 0

    component LegendEntry: RowLayout {
        id: entry

        required property string name
        required property string meaning
        required property color tint

        Layout.fillWidth: true
        Layout.preferredWidth: 1
        spacing: 6

        Rectangle {
            implicitWidth: 9
            implicitHeight: 9
            radius: 4.5
            color: entry.tint
        }
        Label {
            Layout.fillWidth: true
            font.pixelSize: 11
            wrapMode: Text.Wrap
            textFormat: Text.StyledText
            text: "<b>%1:</b> %2".arg(entry.name).arg(entry.meaning)
        }
    }

    component Reading: ColumnLayout {
        id: reading

        required property string title
        required property string value
        property string badge: ""
        required property string detail

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        spacing: 3

        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            font.pixelSize: 11
            color: Theme.secondaryText
            text: reading.title
        }
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredHeight: 20
            spacing: 6

            Label {
                font.bold: true
                text: reading.value
                visible: text !== ""
            }
            Rectangle {
                implicitWidth: badgeText.implicitWidth + 16
                implicitHeight: badgeText.implicitHeight + 4
                radius: height / 2
                color: Theme.control
                visible: reading.badge !== ""

                Label {
                    id: badgeText

                    anchors.centerIn: parent
                    font.pixelSize: 11
                    font.bold: true
                    text: reading.badge
                }
            }
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            font.pixelSize: 11
            color: Theme.secondaryText
            text: reading.detail
        }
    }

    component Line: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: Theme.separator
    }

    contentItem: ColumnLayout {
        spacing: 0

        // Where the bar that stands in for the card has the same buttons.
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 4
            Layout.bottomMargin: 0

            SidebarButton {
                text: qsTr("Hide the probe")
                onClicked: root.hideRequested()
            }
            SimulationButtons {
                simulation: root.simulation
            }
            Label {
                Layout.fillWidth: true
                Layout.rightMargin: 12
                horizontalAlignment: Text.AlignRight
                font.bold: true
                text: qsTr("Probe")
            }
        }
        ProbeMap {
            id: map

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 120
            Layout.margins: 8
            Layout.topMargin: 4
            Layout.bottomMargin: 0
            Layout.preferredHeight: 320
            simulation: root.simulation
            circling: root.simulation.probe.flying && root.released === 2
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            spacing: 12

            LegendEntry {
                name: qsTr("Horizon")
                meaning: qsTr("Point of no return")
                tint: map.horizonColor
            }
            LegendEntry {
                name: qsTr("Photon orbit")
                meaning: qsTr("Where light circles")
                tint: map.lightOrbitColor
            }
            LegendEntry {
                name: qsTr("ISCO")
                meaning: qsTr("Stable orbit limit")
                tint: map.stableOrbitColor
            }
            LegendEntry {
                name: qsTr("Redshift (z)")
                meaning: qsTr("Wave stretching")
                tint: "#ff5d73"
            }
        }
        Line {}
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            spacing: 8

            Reading {
                title: qsTr("Time dilation")
                value: root.simulation.probe.timeDilation
                detail: root.simulation.probe.slowdown
            }
            Reading {
                title: qsTr("Redshift z (stretching)")
                value: root.simulation.probe.redshift
                badge: root.simulation.probe.captured ? "" : map.bandName(map.received)
                detail: root.simulation.probe.captured ? "" : "%1 → %2".arg(map.wavelengthText(map.sent)).arg(map.wavelengthText(map.received))
            }
            Reading {
                title: qsTr("Tidal force")
                value: ""
                badge: root.simulation.probe.tideGrade
                detail: root.simulation.probe.tide
            }
        }
        Line {}
        GridLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            columns: 2
            columnSpacing: 24
            rowSpacing: 8

            Label {
                // All of them alike, so that both columns are as wide.
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: qsTr("Black hole")
            }
            Label {
                // All of them alike, so that both columns are as wide.
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: qsTr("Light source")
            }
            PopUpButton {
                function describe(name: string, mass: real): string {
                    return "%1 (%2)".arg(name).arg(root.simulation.describe_hole(mass));
                }

                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 1
                model: root.holes.map(each => describe(each.name, each.mass))
                currentIndex: root.holes.findIndex(each => each.mass === root.simulation.mass && each.spin === root.simulation.spin)
                displayText: currentIndex < 0 ? describe(qsTr("Custom"), root.simulation.mass) : currentText
                onActivated: index => {
                    root.simulation.mass = root.holes[index].mass;
                    root.simulation.spin = root.holes[index].spin;
                }
            }
            SegmentedButtons {
                labels: [qsTr("280 nm UV"), qsTr("500 nm Cyan"), qsTr("650 nm Red")]
                current: root.sources.indexOf(Math.round(root.simulation.sentWavelength))
                onPicked: index => root.simulation.sentWavelength = root.sources[index]
            }
            SettingSlider {
                Layout.preferredWidth: 1
                label: qsTr("Probe distance")
                valueText: qsTr("%1 Rs").arg((value / 2).toLocaleString(Qt.locale(), "f", 2))
                from: root.simulation.minProbeDistance
                to: 60
                logarithmic: true
                value: root.simulation.probeDistance
                onMoved: value => root.simulation.probeDistance = value
            }
            SettingSlider {
                Layout.preferredWidth: 1
                label: qsTr("Wavelength sent")
                valueText: map.wavelengthText(value)
                from: 200
                to: 750
                value: root.simulation.sentWavelength
                onMoved: value => root.simulation.sentWavelength = value
            }
            SegmentedButtons {
                labels: [qsTr("Hold"), qsTr("Drop"), qsTr("Orbit")]
                current: root.simulation.probe.held ? 0 : root.simulation.probe.flying ? root.released : -1
                disabled: root.simulation.canOrbit ? [] : [2]
                onPicked: index => {
                    root.released = index;
                    if (index === 0)
                        root.simulation.hold_probe();
                    else if (index === 1)
                        root.simulation.drop_probe();
                    else
                        root.simulation.orbit_probe();
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                enabled: root.simulation.probe.flying

                PushButton {
                    Layout.preferredWidth: 1
                    text: qsTr("Slow Down")
                    onClicked: root.simulation.boost_probe(0.95)
                }
                PushButton {
                    Layout.preferredWidth: 1
                    text: qsTr("Speed Up")
                    onClicked: root.simulation.boost_probe(1.05)
                }
            }
            Label {
                Layout.columnSpan: 2
                Layout.preferredWidth: 1
                Layout.fillWidth: true
                elide: Text.ElideRight
                font.pixelSize: 11
                color: Theme.secondaryText
                text: root.simulation.probe.status
            }
        }
    }
}
