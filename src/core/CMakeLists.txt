add_library(humno_core STATIC
    text.c
    error.c
    string_list.c
    document.c
    document_toml.c
    document_json.c
    document_file.c
    identifier.c
    platform_common.c
    catalog.c
    catalog_validate.c
    catalog_app_data.c
    catalog_files.c
    setup_merge.c
    setup.c
    resolve.c
    hook.c
    file_tree.c
    firstboot.c
    options.c
    command_runner.c
)
if(WIN32)
    target_sources(humno_core PRIVATE platform_windows.c)
else()
    target_sources(humno_core PRIVATE platform_posix.c)
endif()
target_include_directories(humno_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(humno_core PRIVATE humno_warnings humno_tomlc17 humno_cjson)
if(NOT WIN32)
    target_link_libraries(humno_core PRIVATE m)
endif()
