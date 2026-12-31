import QtQuick
import QtTest
import UniverseSimulation
import "find.js" as Find

Item {
    id: root

    width: 1000
    height: 860

    Component {
        id: panels

        Item {
            property alias simulation: universe
            property alias card: probeCard
            property alias sandbox: controlPanel

            anchors.fill: parent

            Simulation {
                id: universe
            }
            ProbeCard {
                id: probeCard

                simulation: universe
                maximumHeight: 796
            }
            ControlPanel {
                id: controlPanel

                x: 660
                simulation: universe
                maximumHeight: 828
            }
        }
    }

    TestCase {
        name: "Controls"
        when: windowShown

        property var ui
        property Simulation simulation

        function init(): void {
            ui = createTemporaryObject(panels, root);
            verify(ui);
            simulation = ui.simulation;
            waitForItemPolished(ui.card.contentItem);
        }

        function press(text: string): void {
            const button = Find.button(ui, text);
            verify(button, text);
            verify(button.enabled, text);
            mouseClick(button);
        }

        function test_probe_is_dropped_sent_and_held(): void {
            press("Drop");
            compare(simulation.calls, ["drop"]);
            compare(ui.card.released, 1);
            press("Orbit");
            compare(simulation.calls, ["drop", "orbit"]);
            compare(ui.card.released, 2);
            press("Hold");
            compare(simulation.calls, ["drop", "orbit", "hold"]);
        }

        function test_only_a_flying_probe_changes_speed(): void {
            verify(!Find.button(ui, "Slow Down").enabled);
            verify(!Find.button(ui, "Speed Up").enabled);
            press("Drop");
            press("Slow Down");
            press("Speed Up");
            compare(simulation.calls, ["drop", "boost 0.95", "boost 1.05"]);
        }

        function test_no_orbit_too_close_to_the_hole(): void {
            simulation.canOrbit = false;
            verify(!Find.button(ui, "Orbit").enabled);
            mouseClick(Find.button(ui, "Orbit"));
            compare(simulation.calls, []);
        }

        function test_light_sources_data(): var {
            return [
                {
                    tag: "280 nm UV",
                    wavelength: 280
                },
                {
                    tag: "500 nm Cyan",
                    wavelength: 500
                },
                {
                    tag: "650 nm Red",
                    wavelength: 650
                }
            ];
        }

        function test_light_sources(data: var): void {
            simulation.sentWavelength = 700;
            press(data.tag);
            compare(simulation.sentWavelength, data.wavelength);
        }

        function test_toolbar(): void {
            press("Pause the simulation");
            verify(simulation.paused);
            press("Resume the simulation");
            verify(!simulation.paused);
            press("Reset everything");
            compare(simulation.calls, ["reset"]);
        }

        function test_switch(): void {
            press("Doppler and redshift");
            verify(!simulation.relativisticShift);
        }

        function test_sliders_data(): var {
            return [
                {
                    tag: "Mass",
                    property: "mass",
                    from: 3,
                    to: 1e10
                },
                {
                    tag: "Spin",
                    property: "spin",
                    from: 0,
                    to: 0.998
                },
                {
                    tag: "Disk radius",
                    property: "diskRadius",
                    from: 8,
                    to: 60
                },
                {
                    tag: "Disk colour",
                    property: "diskTemperature",
                    from: 2000,
                    to: 20000
                },
                {
                    tag: "Playback speed",
                    property: "timeRate",
                    from: 0,
                    to: 100
                },
                {
                    tag: "Exposure",
                    property: "exposure",
                    from: 0.05,
                    to: 20
                },
                {
                    tag: "Field of view",
                    property: "fieldOfView",
                    from: 10,
                    to: 110
                },
                {
                    tag: "Probe distance",
                    property: "probeDistance",
                    from: 2.02,
                    to: 60
                },
                {
                    tag: "Wavelength sent",
                    property: "sentWavelength",
                    from: 200,
                    to: 750
                }
            ];
        }

        /// The ends of a slider are the ends of its range.
        function test_sliders(data: var): void {
            const setting = Find.labelled(ui, data.tag);
            verify(setting);
            const slider = Find.all(setting, each => each.visualPosition !== undefined && each.handle !== undefined)[0];
            verify(slider);
            for (const [x, expected] of [[slider.width - 1, data.to], [1, data.from]]) {
                mousePress(slider, slider.width / 2, slider.height / 2);
                mouseMove(slider, x, slider.height / 2);
                mouseRelease(slider, x, slider.height / 2);
                fuzzyCompare(simulation[data.property] / data.to, expected / data.to, 1e-6);
            }
        }

        function test_groups_fold(): void {
            const mass = Find.labelled(ui, "Mass");
            verify(mass.visible);
            press("Black Hole");
            verify(!mass.visible);
            press("Black Hole");
            verify(mass.visible);
        }
    }
}
