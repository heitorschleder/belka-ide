add_library(belka_mcp_core STATIC
    boardclient.h boardclient.cpp
    mcpserver.h mcpserver.cpp
)
target_include_directories(belka_mcp_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_mcp_core PUBLIC Qt6::Core Qt6::Network belka_protocol)

add_executable(belka-mcp main.cpp)
target_link_libraries(belka-mcp PRIVATE belka_mcp_core)
target_compile_definitions(belka-mcp PRIVATE BELKA_VERSION="${PROJECT_VERSION}")
if(APPLE)
    set_target_properties(belka-mcp PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src/app/belka-ide.app/Contents/MacOS")
else()
    set_target_properties(belka-mcp PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/src/app")
endif()

include(GNUInstallDirs)
if(APPLE)
    install(TARGETS belka-mcp RUNTIME DESTINATION "Belka IDE.app/Contents/MacOS")
else()
    install(TARGETS belka-mcp RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
