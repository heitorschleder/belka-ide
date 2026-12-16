add_library(belka_theme STATIC
    theme.h theme.cpp
    ${CMAKE_SOURCE_DIR}/resources/belka-fonts.qrc
)
target_include_directories(belka_theme PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_theme PUBLIC Qt6::Widgets)
