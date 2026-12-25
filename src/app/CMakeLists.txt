add_executable(my_project_app main.cpp)
set_target_properties(my_project_app PROPERTIES OUTPUT_NAME my_project EXPORT_NAME app)
target_link_libraries(my_project_app PRIVATE
    my_project::core
    CLI11::CLI11
    spdlog::spdlog)

set_warnings(my_project_app)
enable_hardening(my_project_app)
enable_coverage(my_project_app)
copy_sanitizer_runtime(my_project_app)
