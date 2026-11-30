add_library(humno_engine STATIC
    engine.c
    engine_hooks.c
    engine_install.c
    plan.c
    install/command_runner.c
    install/disks.c
    install/install_options.c
    install/storage_choice.c
    install/layout.c
    install/offline.c
    install/base_system.c
    install/software.c
    install/bootloader.c
    install/install_review.c
    install/install.c
)
target_include_directories(humno_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/install)
target_link_libraries(humno_engine PUBLIC humno_core humno_ui PRIVATE humno_cjson humno_warnings)

add_executable(humno-engine main.c)
target_link_libraries(humno-engine PRIVATE humno_engine humno_warnings)
