find_package(Qt6 REQUIRED COMPONENTS Test)

# Os arquivos de mídia dos testes são gerados na hora pelo programa ffmpeg (não há arquivos de
# mídia de terceiros no repositório). Sem ffmpeg, os testes que precisam deles são pulados.
find_program(PMEDIA_FFMPEG ffmpeg REQUIRED)

function(pmedia_test name)
    cmake_parse_arguments(T "ENGINE;APP" "" "" ${ARGN})
    set(sources ${name}.cpp fixtures.h)
    if(T_ENGINE OR T_APP)
        list(APPEND sources ${PMEDIA_ENGINE_SOURCES_ABS})
    endif()
    if(T_APP)
        list(APPEND sources
            ${PROJECT_SOURCE_DIR}/src/app/settings.h ${PROJECT_SOURCE_DIR}/src/app/settings.cpp
            ${PROJECT_SOURCE_DIR}/src/app/library.h ${PROJECT_SOURCE_DIR}/src/app/library.cpp
            ${PROJECT_SOURCE_DIR}/src/app/playbackcontroller.h ${PROJECT_SOURCE_DIR}/src/app/playbackcontroller.cpp)
    endif()
    qt_add_executable(${name} ${sources})
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${name} PRIVATE pmediacore Qt6::Test)
    if(T_ENGINE OR T_APP)
        target_link_libraries(${name} PRIVATE PkgConfig::MPV Qt6::Qml)
    endif()
    if(PMEDIA_FFMPEG)
        target_compile_definitions(${name} PRIVATE PMEDIA_FFMPEG="${PMEDIA_FFMPEG}")
    endif()
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 300)
endfunction()

set(PMEDIA_ENGINE_SOURCES_ABS
    ${PROJECT_SOURCE_DIR}/src/engine/mpvnode.h ${PROJECT_SOURCE_DIR}/src/engine/mpvnode.cpp
    ${PROJECT_SOURCE_DIR}/src/engine/mpvplayer.h ${PROJECT_SOURCE_DIR}/src/engine/mpvplayer.cpp)

pmedia_test(tst_playlistio)
pmedia_test(tst_playqueue)
pmedia_test(tst_equalizer)
pmedia_test(tst_metadata)
pmedia_test(tst_coverart)
pmedia_test(tst_library APP)
pmedia_test(tst_statestore)
pmedia_test(tst_settings APP)
pmedia_test(tst_engine ENGINE)
pmedia_test(tst_controller APP)

# Linha de comando: --help e --version funcionam sem tela
add_test(NAME cli_help COMMAND pmedia --help)
add_test(NAME cli_version COMMAND pmedia --version)
set_tests_properties(cli_version PROPERTIES PASS_REGULAR_EXPRESSION "PMedia ${PROJECT_VERSION}")
add_test(NAME cli_bad_option COMMAND pmedia --opcao-que-nao-existe)
set_tests_properties(cli_bad_option PROPERTIES WILL_FAIL TRUE)
