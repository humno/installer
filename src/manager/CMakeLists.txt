add_library(humno_manager STATIC
    cli.c
    workspace.c
    commands_read.c
    commands_interactive.c
    commands_git.c
    commands_hooks.c
    stick_installer.c
)
target_include_directories(humno_manager PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(humno_manager PUBLIC humno_core humno_ui PRIVATE humno_warnings)

add_executable(humno main.c)
target_link_libraries(humno PRIVATE humno_manager humno_warnings)
