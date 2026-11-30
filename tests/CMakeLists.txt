set(HUMNO_TEST_SOURCES
    main.c
    test_text.c
    test_error.c
    test_string_list.c
    test_document.c
    test_document_toml.c
    test_document_json.c
    test_identifier.c
    test_platform.c
    test_catalog.c
    test_catalog_files.c
    test_setup_merge.c
    test_setup.c
    test_resolve.c
    test_engine.c
    test_ui.c
    cli_harness.c
    test_cli.c
    test_cli_git.c
    test_hook.c
    test_firstboot.c
    test_hook_cli.c
    test_install_parts.c
    test_install_run.c
    test_storage_choice.c
)

add_executable(humno-tests ${HUMNO_TEST_SOURCES})
target_link_libraries(humno-tests PRIVATE humno_engine humno_manager humno_ui humno_core humno_fake_runner humno_utest
    humno_warnings)
# Under wine a path starting with / resolves on drive Z:, which wine maps to the Linux root.
target_compile_definitions(humno-tests PRIVATE HUMNO_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    HUMNO_TEST_WORK="${CMAKE_CURRENT_BINARY_DIR}/work")
add_executable(argument_echo argument_echo.c)
target_link_libraries(argument_echo PRIVATE humno_warnings)
add_dependencies(humno-tests argument_echo)
target_compile_definitions(humno-tests PRIVATE HUMNO_TEST_ARGUMENT_ECHO="$<TARGET_FILE:argument_echo>")
add_test(NAME unit COMMAND humno-tests)

add_test(NAME manager_version COMMAND humno --version)
set_tests_properties(manager_version PROPERTIES PASS_REGULAR_EXPRESSION "^humno ${PROJECT_VERSION}")
add_test(NAME engine_version COMMAND humno-engine --version)
set_tests_properties(engine_version PROPERTIES PASS_REGULAR_EXPRESSION "^humno-engine ${PROJECT_VERSION}")

add_test(NAME plan_round_trip
    COMMAND ${CMAKE_COMMAND}
        -DMANAGER=$<TARGET_FILE:humno>
        -DENGINE=$<TARGET_FILE:humno-engine>
        "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
        -DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/fixtures
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/integration/plan_round_trip.cmake)

if(NOT WIN32)
    add_test(NAME stick_install
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/integration/stick-install.sh $<TARGET_FILE:humno>
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures ${CMAKE_CURRENT_BINARY_DIR}/stick-install)
endif()

add_executable(humno-parity-tests parity/test_parity.c)
target_link_libraries(humno-parity-tests PRIVATE humno_core humno_warnings)
add_test(NAME parity COMMAND humno-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/parity/root ${CMAKE_CURRENT_SOURCE_DIR}/parity)
