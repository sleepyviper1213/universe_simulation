pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes
import UniverseSimulation

/// The hole from above, to scale, with the probe and the light it sends to an
/// observer far away. The waves on that light are drawn for looks; the way it
/// bends is not.
Rectangle {
    id: root

    required property Simulation simulation
    /// Whether the probe was sent around the hole, and not dropped or held.
    property bool circling: false
    /// In GM/c²; there are 2 in a Schwarzschild radius.
    property var map: simulation.probe_map(reach)
    readonly property bool captured: simulation.probe.captured
    readonly property real sent: simulation.sentWavelength
    readonly property real received: simulation.probe.receivedWavelength

    /// Where the hole is, in pixels, and how many of them there are in GM/c².
    property real centreX: 0
    property real scaling: 0
    readonly property real centreY: height / 2
    /// From the centre to the observer, in GM/c².
    readonly property real reach: scaling > 0 ? (circling ? 0.81 * height / 2 : edgeTowards(heading)) / scaling : 1
    /// Where the light ends up, as an angle seen from the centre.
    property real heading: 0
    /// The light as drawn, in pixels.
    property list<point> ray: []

    readonly property color horizonColor: "#c8d0e0"
    readonly property color lightOrbitColor: "#ffc02e"
    readonly property color stableOrbitColor: "#35b6f2"

    readonly property string horizonHelp: qsTr("The event horizon. Nothing gets out from inside it, not even light.")
    readonly property string lightOrbitHelp: qsTr("Here gravity bends light so much that it can circle the hole. The orbit is not stable.")
    readonly property string stableOrbitHelp: qsTr("The innermost stable circular orbit. Closer in, a small push is enough to make an orbiting body fall in.")
    readonly property string probeHelp: qsTr("The probe. It sends light straight away from the hole. 1 Rs is the Schwarzschild radius, 2 GM/c².")
    readonly property string sentHelp: qsTr("Wavelength of the light as it leaves the probe. Set it with Wavelength sent.")
    readonly property string observerHelp: qsTr("Stands for someone far away who receives the light. Not to scale.")
    readonly property string receivedHelp: qsTr("Wavelength of the light when it arrives far away: sent × (1 + z).")
    readonly property string lightHelp: qsTr("Light on its way from the probe to the observer. Its colour shows how it is stretched; the waves are drawn for looks.")
    readonly property string diskHelp: qsTr("The disk of hot gas around the hole.")

    /// Its own, as far as it is visible.
    function wavelengthColor(nanometres: real): color {
        // Violet stands for all of ultraviolet, red for all of infrared.
        const visible = Math.max(400, Math.min(680, nanometres));
        return Qt.hsva(0.77 * (680 - visible) / 280, 0.7, 1, 1);
    }

    function bandName(nanometres: real): string {
        return nanometres < 380 ? qsTr("Ultraviolet") : nanometres <= 750 ? qsTr("Visible") : nanometres < 1e6 ? qsTr("Infrared") : qsTr("Radio");
    }

    function wavelengthText(nanometres: real): string {
        return qsTr("%1 nm").arg(nanometres.toLocaleString(Qt.locale(), "f", 0));
    }

    /// Part of the way along the light, from 0 to 1.
    function colorAlong(part: real): color {
        return wavelengthColor(sent * Math.pow(received / sent, part));
    }

    function schwarzschildRadii(radius: real): string {
        return (radius / 2).toLocaleString(Qt.locale(), "f", 2);
    }

    /// From the centre to where an observer is drawn, in pixels, by the edges of
    /// the map.
    function edgeTowards(angle: real): real {
        const x = Math.cos(angle);
        const y = Math.abs(Math.sin(angle));
        const across = (x > 0 ? width - 34 - centreX : centreX - 34) / Math.max(Math.abs(x), 1e-6);
        return Math.min(across, (height / 2 - 30) / Math.max(y, 1e-6));
    }

    /// What there is to say about what is drawn at \a at.
    function helpAt(at: point): string {
        const near = place => Math.hypot(place.x - at.x, place.y - at.y) < 12;
        const labels = [receivedTag, observerTag, sentTag, probeTag, lightOrbitTag, stableOrbitTag, horizonTag];
        for (const label of labels) {
            if (label.visible && label.contains(label.mapFromItem(root, at)))
                return label.help;
        }
        if (flight.visible) {
            if (near(flight.probe))
                return probeHelp;
            if (near(flight.observer))
                return observerHelp;
            if (ray.some(near))
                return lightHelp;
        }
        const radius = Math.hypot(at.x - centreX, at.y - centreY);
        // The rings first, as a small hole leaves little room between them.
        if (Math.abs(radius - map.isco * scaling) < 4)
            return stableOrbitHelp;
        if (Math.abs(radius - map.lightOrbit * scaling) < 4)
            return lightOrbitHelp;
        if (radius < map.horizon * scaling + 2)
            return horizonHelp;
        if (radius < map.diskRadius * scaling)
            return diskHelp;
        return qsTr("The hole from above, to scale. The map zooms to keep the probe in view.");
    }

    /// The light as waves around its way \a line, longer where it is redder.
    function wavy(line: var): var {
        const points = [];
        let phase = 0;
        for (let i = 0; i < line.length; ++i) {
            const x = centreX + line[i].x * scaling;
            const y = centreY + line[i].y * scaling;
            const before = line[Math.max(i - 1, 0)];
            const after = line[Math.min(i + 1, line.length - 1)];
            const dx = after.x - before.x;
            const dy = after.y - before.y;
            const length = Math.hypot(dx, dy);
            const part = i / (line.length - 1);
            phase += 2 * Math.PI * length / 2 * scaling / (60 + 140 * part);
            // None at the ends, which have to meet the probe and the observer.
            const swing = length > 0 ? 6 * Math.sin(Math.PI * part) * Math.sin(phase) / length : 0;
            points.push(Qt.point(x - dy * swing, y + dx * swing));
        }
        return points;
    }

    function update(glide: real): void {
        const distance = Math.hypot(map.probe.x, map.probe.y);
        // With some room around a fast hole, for the light that bends there.
        const ring = (height / 2 - 14) / Math.max(1.05 * map.isco, 4);
        let wantedX = centreX;
        let wantedScaling = ring;
        if (circling) {
            // The whole orbit fits, and the observer outside it.
            wantedX = width / 2;
            wantedScaling = Math.min(ring, 0.59 * height / 2 / distance);
        } else if (!captured) {
            // As held, so that nothing jumps when the probe is dropped.
            wantedX = Math.max(0.2 * width, height / 2);
            // The probe stays well short of the observer.
            wantedScaling = Math.min(ring, 0.55 * width / distance);
        }
        centreX += (wantedX - centreX) * glide;
        scaling += (wantedScaling - scaling) * glide;
        map = simulation.probe_map(reach);
        if (map.light.length > 0) {
            const end = map.light[map.light.length - 1];
            heading = Math.atan2(end.y, end.x);
        }
        ray = wavy(map.light);
        light.requestPaint();
    }

    radius: 8
    color: "#060a14"
    clip: true

    FrameAnimation {
        property bool placed: false

        running: root.visible && root.width > 0 && root.height > 0
        onTriggered: {
            // Glides there in about half a second.
            root.update(placed ? Math.min(1, 7 * frameTime) : 1);
            placed = true;
        }
    }

    HoverHandler {
        id: hover
    }
    HelpTip {
        hovered: hover.hovered
        spot: Qt.rect(hover.point.position.x - 8, hover.point.position.y - 8, 16, 24)
        text: hover.hovered ? root.helpAt(hover.point.position) : ""
    }

    component Tag: Rectangle {
        id: tag

        required property string text
        required property color tint
        required property string help
        /// Of its middle.
        required property point place
        property bool filled: false
        /// Its right edge stays left of this.
        property real limit: parent.width - 4

        x: Math.max(4, Math.min(limit - width, place.x - width / 2))
        y: Math.max(4, Math.min(parent.height - height - 4, place.y - height / 2))
        width: tagText.implicitWidth + 12
        height: tagText.implicitHeight + 4
        radius: 4
        color: filled ? Qt.tint("#e0101014", Qt.alpha(tint, 0.3)) : "#d0101014"
        border.color: tint

        Label {
            id: tagText

            anchors.centerIn: parent
            font.pixelSize: 12
            font.bold: true
            color: tag.filled ? "white" : Qt.tint(tag.tint, "#60ffffff")
            text: tag.text
        }
    }

    component Corner: PathArc {
        radiusX: root.radius
        radiusY: root.radius
    }

    component Ring: Shape {
        id: ring

        required property real radius
        required property color tint

        anchors.fill: parent
        // Smooths the edges, which shapes do not do by themselves.
        layer.enabled: true
        layer.samples: 4

        ShapePath {
            strokeColor: ring.tint
            strokeWidth: 1.5
            strokeStyle: ShapePath.DashLine
            dashPattern: [3, 3]
            fillColor: "transparent"

            PathAngleArc {
                centerX: root.centreX
                centerY: root.centreY
                radiusX: ring.radius
                radiusY: ring.radius
                sweepAngle: 360
            }
        }
    }

    // The disk.
    Shape {
        anchors.fill: parent
        // Smooths the edges, which shapes do not do by themselves.
        layer.enabled: true
        layer.samples: 4

        ShapePath {
            id: disk

            readonly property real radius: Math.max(1, root.map.diskRadius * root.scaling)

            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: root.centreX
                centerY: root.centreY
                centerRadius: disk.radius
                focalX: centerX
                focalY: centerY

                GradientStop {
                    position: 0
                    color: "#c0c06010"
                }
                GradientStop {
                    position: 0.35
                    color: "#50a04c0c"
                }
                GradientStop {
                    position: 1
                    color: "#00804008"
                }
            }

            // All of the map, with its round corners.
            startX: root.radius
            startY: 0

            PathLine {
                x: root.width - root.radius
                y: 0
            }
            Corner {
                x: root.width
                y: root.radius
            }
            PathLine {
                x: root.width
                y: root.height - root.radius
            }
            Corner {
                x: root.width - root.radius
                y: root.height
            }
            PathLine {
                x: root.radius
                y: root.height
            }
            Corner {
                x: 0
                y: root.height - root.radius
            }
            PathLine {
                x: 0
                y: root.radius
            }
            Corner {
                x: root.radius
                y: 0
            }
        }
    }
    Ring {
        radius: root.map.isco * root.scaling
        tint: root.stableOrbitColor
    }
    Ring {
        radius: root.map.lightOrbit * root.scaling
        tint: root.lightOrbitColor
    }
    Rectangle {
        x: root.centreX - width / 2
        y: root.centreY - height / 2
        width: 2 * root.map.horizon * root.scaling
        height: width
        radius: width / 2
        color: "black"
        border.color: root.horizonColor
        border.width: 1.5
    }

    Item {
        anchors.fill: parent
        // There is no room for them on a small hole, and a probe in orbit would
        // run into them.
        visible: !root.circling && root.map.isco * root.scaling > 60

        Tag {
            id: lightOrbitTag

            place: Qt.point(root.centreX, root.centreY - root.map.lightOrbit * root.scaling - 14)
            help: root.lightOrbitHelp
            tint: root.lightOrbitColor
            text: qsTr("%1 Rs Photon").arg(root.schwarzschildRadii(root.map.lightOrbit))
        }
        Tag {
            id: stableOrbitTag

            place: Qt.point(root.centreX - root.map.isco * root.scaling, root.centreY)
            help: root.stableOrbitHelp
            tint: root.stableOrbitColor
            text: qsTr("%1 Rs ISCO").arg(root.schwarzschildRadii(root.map.isco))
        }
        Tag {
            id: horizonTag

            place: Qt.point(root.centreX, root.centreY + root.map.lightOrbit * root.scaling + 14)
            help: root.horizonHelp
            tint: root.horizonColor
            text: qsTr("%1 Rs Horizon").arg(root.schwarzschildRadii(root.map.horizon))
        }
    }

    Item {
        id: flight

        readonly property point probe: root.ray.length > 0 ? root.ray[0] : Qt.point(0, 0)
        readonly property point observer: root.ray.length > 0 ? root.ray[root.ray.length - 1] : Qt.point(0, 0)
        readonly property int side: observer.x < probe.x ? -1 : 1
        /// How much the light goes sideways, from 0 to 1.
        readonly property real sideways: Math.abs(observer.x - probe.x) / Math.max(1, Math.hypot(observer.x - probe.x, observer.y - probe.y))
        /// Whether labels at the probe could run into those at the observer.
        readonly property bool level: side > 0 && Math.abs(observer.y - probe.y) < 24

        /// Middle of a label \a width wide at the probe, on \a row -1 or 1.
        function atProbe(width: real, row: int): point {
            if (!root.circling)
                return Qt.point(probe.x - 10 + width / 2, probe.y + 20 * row);
            // On the inside, and out of the way of the light.
            return Qt.point(probe.x + side * (22 * sideways - 12 - width / 2), probe.y + row * (11 + 9 * sideways));
        }

        /// The same at the observer, on the outside.
        function atObserver(width: real, row: int): point {
            if (!root.circling)
                return Qt.point(observer.x, observer.y + 20 * row);
            return Qt.point(observer.x + side * (width / 2 + 14), observer.y + 11 * row);
        }

        anchors.fill: parent
        visible: !root.captured && root.ray.length > 0

        Canvas {
            id: light

            anchors.fill: parent
            onPaint: {
                const context = getContext("2d");
                context.reset();
                context.lineWidth = 2;
                context.lineCap = "round";
                const ray = root.ray;
                for (let i = 1; i < ray.length; ++i) {
                    context.strokeStyle = root.colorAlong(i / (ray.length - 1));
                    context.beginPath();
                    context.moveTo(ray[i - 1].x, ray[i - 1].y);
                    context.lineTo(ray[i].x, ray[i].y);
                    context.stroke();
                }
            }
        }
        // Some of the light on its way.
        Rectangle {
            property real progress
            readonly property point place: root.ray.length > 0 ? root.ray[Math.round(progress * (root.ray.length - 1))] : Qt.point(0, 0)

            x: place.x - width / 2
            y: place.y - height / 2
            width: 11
            height: 11
            radius: width / 2
            color: root.colorAlong(progress)
            border.color: "white"
            border.width: 2

            NumberAnimation on progress {
                from: 0
                to: 1
                duration: 2600
                loops: Animation.Infinite
                paused: running && root.simulation.paused
            }
        }
        Rectangle {
            x: flight.probe.x - width / 2
            y: flight.probe.y - height / 2
            width: 12
            height: 12
            radius: width / 2
            color: "white"
            border.color: root.wavelengthColor(root.sent)
            border.width: 3
        }
        Rectangle {
            x: flight.observer.x - width / 2
            y: flight.observer.y - height / 2
            width: 14
            height: 14
            radius: width / 2
            color: "#101014"
            border.color: root.horizonColor
            border.width: 2

            Rectangle {
                anchors.centerIn: parent
                width: 4
                height: 4
                radius: 2
                color: "white"
            }
        }
        Tag {
            id: probeTag

            place: flight.atProbe(width, -1)
            limit: flight.level && !root.circling ? observerTag.x - 6 : parent.width - 4
            help: root.probeHelp
            tint: root.horizonColor
            text: qsTr("Probe %1").arg(root.simulation.probe.distance)
        }
        Tag {
            id: sentTag

            place: flight.atProbe(width, 1)
            limit: flight.level && !root.circling ? receivedTag.x - 6 : parent.width - 4
            help: root.sentHelp
            filled: true
            tint: root.wavelengthColor(root.sent)
            text: root.wavelengthText(root.sent) + " " + root.bandName(root.sent)
        }
        Tag {
            id: observerTag

            place: flight.atObserver(width, -1)
            help: root.observerHelp
            tint: root.horizonColor
            text: qsTr("Observer")
        }
        Tag {
            id: receivedTag

            place: flight.atObserver(width, 1)
            help: root.receivedHelp
            filled: true
            tint: root.wavelengthColor(root.received)
            text: root.wavelengthText(root.received) + " " + root.bandName(root.received)
        }
    }
}
