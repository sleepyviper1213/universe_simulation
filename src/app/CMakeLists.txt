qt_add_executable(universe_simulation_app MACOSX_BUNDLE
    main.cpp)
set_target_properties(universe_simulation_app PROPERTIES
    OUTPUT_NAME universe_simulation
    MACOSX_BUNDLE_BUNDLE_NAME "Universe Simulation"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.universe-simulation.app"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
# Puts the module at the resource path loadFromModule() looks in.
qt_policy(SET QTP0001 NEW)
set_target_properties(universe_simulation_app PROPERTIES AUTOMOC ON)
set(_qml_files
    qml/ControlPanel.qml
    qml/Figure.qml
    qml/IconButton.qml
    qml/Main.qml
    qml/SettingSlider.qml)
# In the module they sit at the top, without the folder.
foreach(_file IN LISTS _qml_files)
    get_filename_component(_name ${_file} NAME)
    set_source_files_properties(${_file} PROPERTIES QT_RESOURCE_ALIAS ${_name})
endforeach()
qt_add_qml_module(universe_simulation_app
    URI UniverseSimulation
    QML_FILES ${_qml_files}
    SOURCES
    black_hole_view.cpp
    black_hole_view.hpp
    simulation.cpp
    simulation.hpp
    underlay_renderer.cpp
    underlay_renderer.hpp)
# The generated type registrations include the headers by file name alone.
target_include_directories(universe_simulation_app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(universe_simulation_app PRIVATE
    universe_simulation::core
    universe_simulation::render
    Qt6::Quick
    spdlog::spdlog)

get_target_property(_shaders universe_simulation_shaders METAL_LIBRARY)
target_sources(universe_simulation_app PRIVATE ${_shaders})
set_source_files_properties(${_shaders} PROPERTIES
    GENERATED TRUE
    MACOSX_PACKAGE_LOCATION Resources)
add_dependencies(universe_simulation_app universe_simulation_shaders)

set_warnings(universe_simulation_app)
enable_hardening(universe_simulation_app)
enable_coverage(universe_simulation_app)
copy_sanitizer_runtime(universe_simulation_app)
