cmake_minimum_required(VERSION 3.21)
project(Audire VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(AUDIRE_BUILD_TESTS "Compilar os testes automáticos" ON)
option(AUDIRE_BUILD_BENCH "Compilar o audirebench (medições de desempenho)" OFF)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Sql DBus OpenGL)
find_package(PkgConfig REQUIRED)
# Motor de reprodução: libmpv (Debian: libmpv-dev). Metadados e capas: libavformat do FFmpeg,
# que a própria libmpv já usa (Debian: libavformat-dev, libavcodec-dev, libavutil-dev).
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv>=1.109)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat>=60 libavcodec>=60 libavutil>=58)
include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.7)

# ---------- Núcleo (sem interface) ----------
# Formatos, metadados, capas, listas M3U/PLS, fila, equalizador, banco de dados, indexação e
# histórico. Biblioteca estática usada pelo aplicativo, pelos testes e pelo bench.
add_library(audirecore STATIC
    src/core/mediaformats.h src/core/mediaformats.cpp
    src/core/naturalsort.h
    src/core/metadatareader.h src/core/metadatareader.cpp
    src/core/coverart.h src/core/coverart.cpp
    src/core/playlistio.h src/core/playlistio.cpp
    src/core/playqueue.h src/core/playqueue.cpp
    src/core/equalizer.h src/core/equalizer.cpp
    src/core/database.h src/core/database.cpp
    src/core/libraryscanner.h src/core/libraryscanner.cpp
    src/core/statestore.h src/core/statestore.cpp
)
target_include_directories(audirecore PUBLIC src)
# Tipos do núcleo vistos pelo QML (PlayQueue): o registro de tipos precisa dos metadados do moc
qt_extract_metatypes(audirecore)
target_link_libraries(audirecore PUBLIC Qt6::Core Qt6::Gui Qt6::Sql PkgConfig::FFMPEG)
target_compile_definitions(audirecore PUBLIC AUDIRE_VERSION="${PROJECT_VERSION}"
                                             QT_NO_CAST_FROM_ASCII QT_NO_URL_CAST_FROM_STRING)

# ---------- Motor (libmpv) ----------
set(AUDIRE_ENGINE_SOURCES
    src/engine/mpvnode.h src/engine/mpvnode.cpp
    src/engine/mpvplayer.h src/engine/mpvplayer.cpp
)

# ---------- Aplicativo ----------
qt_add_executable(audire src/main.cpp)

qt_add_qml_module(audire
    URI Audire
    VERSION 1.0
    DEPENDENCIES QtQuick
    SOURCES
        ${AUDIRE_ENGINE_SOURCES}
        src/engine/mpvvideoitem.h src/engine/mpvvideoitem.cpp
        src/app/qmltypes.h
        src/app/settings.h src/app/settings.cpp
        src/app/library.h src/app/library.cpp
        src/app/playbackcontroller.h src/app/playbackcontroller.cpp
        src/app/application.h src/app/application.cpp
        src/app/mpris.h src/app/mpris.cpp
        src/app/inhibitor.h src/app/inhibitor.cpp
        src/app/singleinstance.h src/app/singleinstance.cpp
        src/ui/iconprovider.h src/ui/iconprovider.cpp
        src/ui/coverprovider.h src/ui/coverprovider.cpp
    QML_FILES
        qml/Main.qml
        qml/pages/HomePage.qml
        qml/pages/LibraryPage.qml
        qml/pages/LibrarySidebar.qml
        qml/pages/NowPlayingPage.qml
        qml/pages/VideoPage.qml
        qml/TransportBar.qml
        qml/VideoControls.qml
        qml/QueuePanel.qml
        qml/MiniPlayer.qml
        qml/SettingsWindow.qml
        qml/EqualizerWindow.qml
        qml/controls/MediaIcon.qml
        qml/controls/IconButton.qml
        qml/controls/EqSlider.qml
        qml/controls/CoverArt.qml
        qml/controls/TimeSlider.qml
        qml/controls/VolumeControl.qml
        qml/controls/SettingRow.qml
        qml/controls/SettingSwitch.qml
        qml/controls/OptionSelector.qml
        qml/controls/NumberStepper.qml
        qml/controls/TrackRow.qml
        qml/dialogs/ResumeBanner.qml
        qml/dialogs/InfoDialog.qml
        qml/dialogs/PlaylistPickerDialog.qml
)

qt_add_resources(audire icons
    PREFIX "/audire/icons"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons"
    FILES assets/icons/audire.svg
)

# O registro de tipos QML gerado inclui os cabeçalhos pelo nome simples
target_include_directories(audire PRIVATE src src/app src/core src/engine src/ui)

target_link_libraries(audire PRIVATE
    audirecore PkgConfig::MPV
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Sql Qt6::DBus Qt6::OpenGL)

# A aparência (tema, janela Liquid Glass com desfoque do KWin, barra de título, botões, menus,
# diálogos, avisos, barra lateral) vem do módulo QML Perspicio.UI (pacote
# qml6-module-perspicio-ui), instalado no sistema. O Audire não leva cópia da biblioteca.

# ---------- Instalação ----------
install(TARGETS audire RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/audire.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/org.perspicioos.audire.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES docs/audire.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES assets/icons/audire.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
foreach(size 16 22 24 32 48 64 128 256)
    if(EXISTS ${CMAKE_SOURCE_DIR}/assets/icons/audire-${size}.png)
        install(FILES assets/icons/audire-${size}.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
                RENAME audire.png)
    endif()
endforeach()

# ---------- Medições de desempenho (audirebench) ----------
if(AUDIRE_BUILD_BENCH)
    qt_add_executable(audirebench bench/audirebench.cpp ${AUDIRE_ENGINE_SOURCES})
    target_include_directories(audirebench PRIVATE src)
    target_link_libraries(audirebench PRIVATE audirecore PkgConfig::MPV Qt6::Qml)
endif()

# ---------- Testes ----------
if(AUDIRE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
