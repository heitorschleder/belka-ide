add_library(belka_terminal_core STATIC
    pty.h pty.cpp
    terminalscreen.h terminalscreen.cpp
)
target_include_directories(belka_terminal_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_terminal_core PUBLIC Qt6::Core PRIVATE PkgConfig::VTERM util)

add_library(belka_terminal STATIC
    terminalwidget.h terminalwidget.cpp
)
target_include_directories(belka_terminal PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_terminal PUBLIC Qt6::Widgets belka_terminal_core PRIVATE PkgConfig::VTERM)
