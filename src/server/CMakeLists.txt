add_library(belka_server_core STATIC
    agentdetector.h agentdetector.cpp
)
target_include_directories(belka_server_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_server_core PUBLIC Qt6::Core belka_protocol belka_terminal_core)
