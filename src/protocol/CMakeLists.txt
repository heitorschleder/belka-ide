add_library(belka_protocol STATIC
    protocol.h protocol.cpp
)
target_include_directories(belka_protocol PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_protocol PUBLIC Qt6::Core)
