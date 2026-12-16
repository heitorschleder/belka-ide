add_library(belka_diff STATIC
    diffdocument.h
    worddiff.h worddiff.cpp
    codehighlighter.h codehighlighter.cpp
    chunkminimap.h chunkminimap.cpp
    sidebysidediffview.h sidebysidediffview.cpp
    unifieddiffview.h unifieddiffview.cpp
)
target_include_directories(belka_diff PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_diff PUBLIC Qt6::Widgets belka_theme)
