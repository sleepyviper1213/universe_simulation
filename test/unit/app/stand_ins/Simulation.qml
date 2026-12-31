import QtQuick

/// Stands in for the class behind the window. It has the same properties, and a
/// probe that stays where a test puts it, around a hole without spin.
QtObject {
    id: root

    property real mass: 10
    property real spin: 0
    property real probeDistance: 28
    property real minProbeDistance: 2.02
    property bool canOrbit: true
    property real diskRadius: 22
    property real diskTemperature: 4500
    property real timeRate: 15
    property real fieldOfView: 50
    property real exposure: 0.5
    property real maxRenderScale: 1
    property bool relativisticShift: true
    property bool paused: false
    property real sentWavelength: 500

    /// Where the probe is: in GM/c², and as an angle around the hole.
    property real radius: probeDistance
    property real angle: 0
    property bool held: true
    property bool captured: false
    /// Each call of a function that does something, such as "boost 0.95".
    property list<string> calls: []

    readonly property var figures: ({
            renderScale: "1.00× (auto)",
            frameRate: "60 fps",
            horizon: "29.53 km",
            lightOrbit: "44.3 km",
            isco: "88.6 km",
            iscoPeriod: "4.55 ms",
            rocheLimit: "3,660,000 km",
            cameraDistance: "40.0 GM/c² (590.7 km)",
            clockRate: "0.9747",
            farTime: "456 ms",
            cameraTime: "444 ms",
            lightEnergy: "1 ± 3.0E-06",
            shadowWidth: "14.55°"
        })
    readonly property var probe: ({
            held: held,
            flying: !held && !captured,
            captured: captured,
            status: "Somewhere",
            distance: "%1 Rs".arg((radius / 2).toFixed(2)),
            timeDilation: "1 s probe = 1.031 s observer",
            slowdown: "1.031× slower on probe",
            redshift: "+0.031",
            receivedWavelength: sentWavelength * 1.031,
            tide: "948.7 g over 2 m",
            tideGrade: "Deadly"
        })

    function probe_map(edge: real): var {
        const map = {
            horizon: 2,
            lightOrbit: 3,
            isco: 6,
            diskRadius: diskRadius,
            probe: Qt.point(0, 0),
            light: []
        };
        if (captured)
            return map;
        const end = Math.max(edge, radius);
        for (let i = 0; i <= 96; ++i) {
            const at = radius + (end - radius) * i / 96;
            map.light.push(Qt.point(at * Math.cos(angle), -at * Math.sin(angle)));
        }
        map.probe = map.light[0];
        return map;
    }

    function explain_picture(point: point, size: size): string {
        calls.push("explain %1 %2 of %3 %4".arg(point.x).arg(point.y).arg(size.width).arg(size.height));
        return "What the picture shows";
    }

    function describe_hole(mass: real): string {
        return "%1 M☉".arg(mass);
    }

    function hold_probe(): void {
        calls.push("hold");
        held = true;
    }

    function drop_probe(): void {
        calls.push("drop");
        held = false;
    }

    function orbit_probe(): void {
        calls.push("orbit");
        held = false;
    }

    function boost_probe(factor: real): void {
        calls.push("boost %1".arg(factor));
    }

    function orbit(dx: real, dy: real): void {
        calls.push("turn");
    }

    function zoom(factor: real): void {
        calls.push("zoom");
    }

    function reset(): void {
        calls.push("reset");
    }
}
