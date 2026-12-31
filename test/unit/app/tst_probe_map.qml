import QtQuick
import QtTest
import UniverseSimulation
import "find.js" as Find

Item {
    id: root

    width: 600
    height: 400

    Simulation {
        id: universe
    }

    ProbeMap {
        id: map

        width: 544
        height: 320
        simulation: universe
    }

    TextMetrics {
        id: narrow

        text: "iiii"
    }

    TextMetrics {
        id: wide

        text: "MMMM"
    }

    TestCase {
        name: "ProbeMap"
        when: windowShown

        function initTestCase(): void {
            // Boxes stand in for letters then, and labels are far too wide.
            verify(narrow.advanceWidth < wide.advanceWidth, "Qt found no fonts");
        }

        function init(): void {
            map.height = 320;
            map.circling = false;
            universe.captured = false;
            universe.held = true;
            universe.angle = 0;
            universe.radius = 28;
            universe.sentWavelength = 750;
        }

        /// Lets the map arrive where it glides to.
        function settle(): void {
            for (let i = 0; i < 5; ++i)
                map.update(1);
        }

        function labels(): var {
            return Find.all(map, each => each.place !== undefined && each.tint !== undefined && each.visible);
        }

        function verifyApart(): void {
            const shown = labels();
            for (const [i, a] of shown.entries()) {
                verify(a.x >= 0 && a.y >= 0 && a.x + a.width <= map.width && a.y + a.height <= map.height, "off the map: " + a.text);
                for (const b of shown.slice(i + 1)) {
                    const apart = a.x + a.width <= b.x || b.x + b.width <= a.x || a.y + a.height <= b.y || b.y + b.height <= a.y;
                    verify(apart, "%1 over %2".arg(a.text).arg(b.text));
                }
            }
        }

        function verifyComplete(): void {
            const texts = labels().map(each => each.text);
            for (const start of ["Probe ", "Observer", map.wavelengthText(map.sent), map.wavelengthText(map.received)])
                verify(texts.some(each => each.startsWith(start)), "no label " + start);
        }

        function test_straight_data(): var {
            const rows = [];
            for (const held of [true, false]) {
                for (const radius of [2.1, 4, 8, 14, 28, 34, 60]) {
                    for (const sent of [200, 280, 750])
                        rows.push({
                            tag: "%1 at %2, %3 nm".arg(held ? "held" : "dropped").arg(radius).arg(sent),
                            held: held,
                            radius: radius,
                            sent: sent
                        });
                }
            }
            return rows;
        }

        function test_straight(data: var): void {
            universe.held = data.held;
            universe.radius = data.radius;
            universe.sentWavelength = data.sent;
            settle();
            verifyComplete();
            verifyApart();
        }

        function test_orbit_data(): var {
            const rows = [];
            for (const radius of [4, 8, 28, 60]) {
                for (const sent of [280, 750])
                    rows.push({
                        tag: "at %1, %2 nm".arg(radius).arg(sent),
                        radius: radius,
                        sent: sent
                    });
            }
            return rows;
        }

        function test_orbit(data: var): void {
            universe.held = false;
            map.circling = true;
            universe.radius = data.radius;
            universe.sentWavelength = data.sent;
            for (let degrees = 0; degrees < 360; degrees += 5) {
                universe.angle = degrees * Math.PI / 180;
                settle();
                verifyComplete();
                verifyApart();
            }
        }

        function test_nothing_jumps_when_the_probe_is_dropped(): void {
            settle();
            const before = [map.centreX, map.scaling];
            universe.held = false;
            settle();
            compare([map.centreX, map.scaling], before);
        }

        function test_no_probe_once_captured(): void {
            universe.held = false;
            universe.captured = true;
            settle();
            verify(!labels().some(each => each.text.startsWith("Probe ")));
        }

        function test_help_tells_what_is_there(): void {
            universe.radius = 14;
            settle();
            const at = radius => Qt.point(map.centreX - radius * map.scaling * Math.SQRT1_2, map.centreY - radius * map.scaling * Math.SQRT1_2);
            compare(map.helpAt(at(0)), map.horizonHelp);
            compare(map.helpAt(at(3)), map.lightOrbitHelp);
            compare(map.helpAt(at(6)), map.stableOrbitHelp);
            compare(map.helpAt(at(4.5)), map.diskHelp);
            compare(map.helpAt(map.ray[0]), map.probeHelp);
            compare(map.helpAt(map.ray[map.ray.length - 1]), map.observerHelp);
            compare(map.helpAt(map.ray[48]), map.lightHelp);
            for (const label of labels())
                compare(map.helpAt(Qt.point(label.x + 2, label.y + 2)), label.help);
        }
    }
}
