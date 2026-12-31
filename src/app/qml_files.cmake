# The QML files of the module UniverseSimulation, for the application and for the
# tests in test/unit/app. Sets UNIVERSE_SIMULATION_QML_FILES in the directory that
# includes this, as properties of source files hold for one directory only.
set(UNIVERSE_SIMULATION_QML_FILES
    qml/Main.qml
    qml/ViewMenu.qml
    qml/controls/Figure.qml
    qml/controls/HelpTip.qml
    qml/controls/IconButton.qml
    qml/controls/Panel.qml
    qml/controls/PopUpButton.qml
    qml/controls/PushButton.qml
    qml/controls/SegmentedButtons.qml
    qml/controls/SettingGroup.qml
    qml/controls/SettingSlider.qml
    qml/controls/SidebarButton.qml
    qml/controls/Theme.qml
    qml/controls/ToggleSwitch.qml
    qml/panels/ControlPanel.qml
    qml/panels/ProbeCard.qml
    qml/panels/ProbeMap.qml
    qml/panels/SimulationButtons.qml)
list(TRANSFORM UNIVERSE_SIMULATION_QML_FILES PREPEND ${CMAKE_CURRENT_LIST_DIR}/)
# In the module they sit at the top, without the folders.
foreach(_file IN LISTS UNIVERSE_SIMULATION_QML_FILES)
    get_filename_component(_name ${_file} NAME)
    set_source_files_properties(${_file} PROPERTIES QT_RESOURCE_ALIAS ${_name})
endforeach()
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/qml/controls/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE)
