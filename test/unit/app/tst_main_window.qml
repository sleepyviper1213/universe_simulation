import QtQuick
import QtTest
import UniverseSimulation
import "find.js" as Find

Item {
    id: root

    width: 10
    height: 10

    Component {
        id: windows

        Main {}
    }

    TestCase {
        name: "MainWindow"
        when: windowShown

        property var window
        property var simulation
        /// Free of panels.
        readonly property point open: Qt.point(800, 400)

        function init(): void {
            window = createTemporaryObject(windows, root);
            verify(window);
            window.requestActivate();
            tryVerify(() => window.active);
            simulation = Find.all(window, each => each.calls !== undefined)[0];
            verify(simulation);
        }

        function explained(): int {
            return simulation.calls.filter(each => each.startsWith("explain")).length;
        }

        function pointAt(x: real, y: real): void {
            mouseMove(window.contentItem, x, y);
        }

        function test_picture_is_explained_where_the_pointer_rests(): void {
            pointAt(open.x, open.y);
            compare(explained(), 0);
            tryVerify(() => explained() === 1);
            compare(simulation.calls, ["explain 800 400 of 1440 860"]);
            tryVerify(() => Find.shownTips(window).some(each => each.text === "What the picture shows"));

            pointAt(open.x + 5, open.y);
            tryVerify(() => Find.shownTips(window).length === 0);
            tryVerify(() => explained() === 2);
        }

        function test_picture_is_not_explained_through_a_panel_data(): var {
            return [
                {
                    tag: "sandbox",
                    x: 1300
                },
                {
                    tag: "probe",
                    x: 300
                }
            ];
        }

        function test_picture_is_not_explained_through_a_panel(data: var): void {
            pointAt(open.x, open.y);
            pointAt(data.x, 200);
            // Longer than it takes to be at rest.
            wait(800);
            compare(explained(), 0);
        }

        function test_picture_is_not_explained_during_a_drag(): void {
            mousePress(window.contentItem, open.x, open.y);
            for (let i = 1; i <= 10; ++i)
                pointAt(open.x + 5 * i, open.y);
            wait(800);
            verify(simulation.calls.includes("turn"));
            compare(explained(), 0);
            mouseRelease(window.contentItem, open.x + 50, open.y);
        }

        function test_wheel_zooms(): void {
            mouseWheel(window.contentItem, open.x, open.y, 0, 120);
            verify(simulation.calls.includes("zoom"));
        }

        function test_h_hides_the_panels(): void {
            const panels = Find.all(window, each => each.hideRequested !== undefined);
            compare(panels.length, 2);
            verify(panels.every(each => each.visible));
            keyClick(Qt.Key_H);
            verify(panels.every(each => !each.visible));
            pointAt(open.x, open.y);
            wait(800);
            compare(explained(), 0);
            keyClick(Qt.Key_H);
            verify(panels.every(each => each.visible));
        }

        function test_space_pauses(): void {
            keyClick(Qt.Key_Space);
            verify(simulation.paused);
            keyClick(Qt.Key_Space);
            verify(!simulation.paused);
        }

        function test_one_panel_at_a_time_in_a_narrow_window(): void {
            const [card, sandbox] = [Find.all(window, each => each.released !== undefined && each.hideRequested !== undefined)[0], Find.all(window, each => each.hideRequested !== undefined && each.released === undefined)[0]];
            window.width = 700;
            tryVerify(() => !sandbox.visible && card.visible);
            window.toggleSandbox();
            verify(sandbox.visible && !card.visible);
            window.width = 1440;
            tryVerify(() => sandbox.visible && card.visible);
        }
    }
}
