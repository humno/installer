set(HUMNO_CORE_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)

option(HUMNO_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(HUMNO_STATIC "Link every executable statically" OFF)
option(HUMNO_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

add_library(humno_warnings INTERFACE)
target_compile_options(humno_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes)
if(HUMNO_WARNINGS_AS_ERRORS)
    target_compile_options(humno_warnings INTERFACE -Werror)
endif()

if(HUMNO_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
if(HUMNO_STATIC)
    add_link_options(-static)
endif()
if(WIN32)
    # MinGW's default printf follows msvcrt, which does not understand %zu or %lld.
    add_compile_definitions(__USE_MINGW_ANSI_STDIO=1)
endif()

add_subdirectory(${HUMNO_CORE_ROOT}/vendor ${CMAKE_CURRENT_BINARY_DIR}/humno-core/vendor)
add_subdirectory(${HUMNO_CORE_ROOT}/src/core ${CMAKE_CURRENT_BINARY_DIR}/humno-core/core)

add_library(humno_fake_runner STATIC ${HUMNO_CORE_ROOT}/tests/fake_runner.c)
target_include_directories(humno_fake_runner PUBLIC ${HUMNO_CORE_ROOT}/tests)
target_link_libraries(humno_fake_runner PUBLIC humno_core PRIVATE humno_warnings)
