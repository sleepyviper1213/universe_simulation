import QtQuick
import QtTest
import UniverseSimulation
import "find.js" as Find

Item {
    id: root

    width: 1000
    height: 860

    Simulation {
        id: universe
    }

    ProbeCard {
        id: card

        simulation: universe
        maximumHeight: 796
    }

    ControlPanel {
        id: sandbox

        x: 660
        y: 16
        simulation: universe
        maximumHeight: 828
    }

    Figure {
        id: lowest

        anchors.bottom: parent.bottom
        width: 300
        label: "Lowest"
        value: "0"
        help: "There is no room below."
    }

    TestCase {
        name: "Tooltips"
        when: windowShown

        function init(): void {
            universe.canOrbit = true;
            // Off everything.
            mouseMove(root, 620, 700);
            tryVerify(() => Find.shownTips(root).length === 0);
        }

        /// Rests the pointer in the middle of \a item, and returns the only help
        /// that then shows.
        function helpOn(item: Item): var {
            mouseMove(item, item.width / 2 - 1, item.height / 2);
            mouseMove(item, item.width / 2, item.height / 2);
            tryVerify(() => Find.shownTips(root).length > 0, 3000);
            const tips = Find.shownTips(root);
            compare(tips.length, 1);
            return tips[0];
        }

        function test_everything_has_help(): void {
            // The name and value over a slider are part of it.
            const explained = Find.all(root, each => each.help !== undefined && each.parent?.valueText === undefined);
            verify(explained.length > 30);
            for (const each of explained)
                verify(each.help !== "", "no help for " + (each.label ?? each.title ?? each.name ?? each.text));
            for (const buttons of Find.all(root, each => each.labels !== undefined && each.helps !== undefined)) {
                compare(buttons.helps.length, buttons.labels.length);
                verify(buttons.helps.every(each => each !== ""));
            }
        }

        function test_help_is_below(): void {
            const mass = Find.labelled(sandbox, "Mass");
            const tip = helpOn(mass);
            compare(tip.text, mass.help);
            verify(tip.y >= mass.height);
        }

        function test_help_is_above_at_the_bottom_of_the_window(): void {
            const tip = helpOn(lowest);
            compare(tip.text, lowest.help);
            verify(tip.y + tip.height <= 0);
        }

        function test_icon_buttons_have_their_name(): void {
            const reset = Find.button(card, "Reset everything");
            compare(helpOn(reset).text, reset.text);
        }

        function test_disabled_choice_says_why(): void {
            universe.canOrbit = false;
            verify(helpOn(Find.button(card, "Orbit")).text.startsWith("Too close"));
        }

        function test_disabled_button_says_why(): void {
            verify(helpOn(Find.button(card, "Slow Down")).text.startsWith("Only for a flying probe"));
        }
    }
}
