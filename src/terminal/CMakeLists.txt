add_library(belka_terminal STATIC
    pty.h pty.cpp
    terminalwidget.h terminalwidget.cpp
)
target_include_directories(belka_terminal PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_terminal PUBLIC Qt6::Widgets PRIVATE PkgConfig::VTERM util)
