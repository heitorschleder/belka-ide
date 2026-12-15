add_library(belka_app STATIC
    theme.h theme.cpp
    icons.h icons.cpp
    toolrail.h toolrail.cpp
    topbar.h topbar.cpp
    frameless.h frameless.cpp
    island.h island.cpp
    settingsdialog.h settingsdialog.cpp
    ${CMAKE_SOURCE_DIR}/resources/belka.qrc
    consoleview.h consoleview.cpp
    gittoolview.h gittoolview.cpp
    mainwindow.h mainwindow.cpp
)
target_include_directories(belka_app PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/app)
target_link_libraries(belka_app PUBLIC Qt6::Widgets Qt6::Svg Qt6::Concurrent belka_herdr belka_terminal belka_git belka_diff belka_review)

add_executable(belka-ide main.cpp)
target_link_libraries(belka-ide PRIVATE belka_app)

include(GNUInstallDirs)
install(TARGETS belka-ide RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_SOURCE_DIR}/packaging/belka-ide.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_SOURCE_DIR}/assets/logo-classico.svg RENAME belka-ide.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
