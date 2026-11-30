add_library(humno_ui STATIC ui_ansi.c ui_scripted.c)
target_include_directories(humno_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(humno_ui PUBLIC humno_core PRIVATE humno_warnings)
