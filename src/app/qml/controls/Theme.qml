pragma Singleton

import QtQuick

/// The colours and measures of the controls: those of macOS in its dark
/// appearance.
QtObject {
    readonly property SystemPalette system: SystemPalette {}
    /// What the user chose in System Settings; Qt tells from 6.7 on.
    readonly property color accent: system.accent ?? "#0a84ff"
    readonly property color text: "#dfffffff"
    readonly property color secondaryText: "#8cffffff"
    readonly property color separator: "#1affffff"
    /// See-through, as the picture goes on behind it.
    readonly property color panel: "#e61e1e20"
    readonly property color panelBorder: "#33ffffff"
    /// Of what can be pressed, and what is.
    readonly property color control: "#28ffffff"
    readonly property color controlPressed: "#46ffffff"
    /// Of a groove that something slides in.
    readonly property color groove: "#1cffffff"
    readonly property color selected: "#ff636366"
    readonly property color menu: "#fa2a2a2c"

    readonly property int panelRadius: 12
    readonly property int controlRadius: 6
    readonly property int controlHeight: 24
}
