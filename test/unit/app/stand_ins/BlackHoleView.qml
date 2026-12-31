import QtQuick
import UniverseSimulation

/// Stands in for the view that draws with Metal.
Item {
    required property Simulation simulation

    signal failed(reason: string)
}
