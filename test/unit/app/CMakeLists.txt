# Runs the QML files of the application with Qt Quick Test. The classes behind them
# draw with Metal, so stand_ins/ has QML types that take their place: the tests
# need no GPU, and no screen.
include(${PROJECT_SOURCE_DIR}/src/app/qml_files.cmake)
set(_stand_ins stand_ins/BlackHoleView.qml stand_ins/Simulation.qml)
foreach(_file IN LISTS _stand_ins)
    get_filename_component(_name ${_file} NAME)
    set_source_files_properties(${_file} PROPERTIES QT_RESOURCE_ALIAS ${_name})
endforeach()

# Puts the module at the resource path the engine looks in.
qt_policy(SET QTP0001 NEW)
qt_add_executable(universe_simulation_ui_test main.cpp)
set_target_properties(universe_simulation_ui_test PROPERTIES AUTOMOC ON)
qt_add_qml_module(universe_simulation_ui_test
    URI UniverseSimulation
    QML_FILES ${UNIVERSE_SIMULATION_QML_FILES} ${_stand_ins})
target_link_libraries(universe_simulation_ui_test PRIVATE Qt6::Quick Qt6::QuickTest)
set_warnings(universe_simulation_ui_test)
enable_coverage(universe_simulation_ui_test)
copy_sanitizer_runtime(universe_simulation_ui_test)

set(_environment QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software)
if(WIN32)
    # Without a screen Qt does not look for the fonts of Windows by itself.
    file(TO_CMAKE_PATH "$ENV{WINDIR}/Fonts" _fonts)
    list(APPEND _environment QT_QPA_FONTDIR=${_fonts})
endif()

# A test for each file, so that CTest runs them side by side.
foreach(_name IN ITEMS controls main_window probe_map tooltips)
    add_test(NAME ui.${_name}
        COMMAND universe_simulation_ui_test
            -input ${CMAKE_CURRENT_SOURCE_DIR}/tst_${_name}.qml)
    set_tests_properties(ui.${_name} PROPERTIES
        LABELS ui
        TIMEOUT 60
        ENVIRONMENT "${_environment}")
    if(WIN32)
        set_tests_properties(ui.${_name} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
endforeach()
