import QtQuick
import UniverseSimulation

/// Shows or hides a panel, with the sign that macOS has for its side bars: a
/// window with a few lines in the bar.
IconButton {
    /// Whether the panel is at the right edge of the window.
    property bool onRight: false

    readonly property string leftBar: "M3 4 H21 A2 2 0 0 1 23 6 V18 A2 2 0 0 1 21 20 H3 A2 2 0 0 1 1 18 V6 A2 2 0 0 1 3 4 Z M2.5 5.5 V18.5 H9 V5.5 Z M10.5 5.5 V18.5 H21.5 V5.5 Z M4 7.5 H7.5 V8.8 H4 Z M4 10.2 H7.5 V11.5 H4 Z M4 12.9 H7.5 V14.2 H4 Z"
    readonly property string rightBar: "M3 4 H21 A2 2 0 0 1 23 6 V18 A2 2 0 0 1 21 20 H3 A2 2 0 0 1 1 18 V6 A2 2 0 0 1 3 4 Z M2.5 5.5 V18.5 H13.5 V5.5 Z M15 5.5 V18.5 H21.5 V5.5 Z M16.5 7.5 H20 V8.8 H16.5 Z M16.5 10.2 H20 V11.5 H16.5 Z M16.5 12.9 H20 V14.2 H16.5 Z"

    iconPath: onRight ? rightBar : leftBar
}
