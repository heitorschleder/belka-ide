belka_add_test(tst_mcp SOURCES tst_mcp.cpp LIBS belka_mcp_core)
target_compile_definitions(tst_mcp PRIVATE
    BELKA_MCP_PATH="$<TARGET_FILE:belka-mcp>"
    BELKA_IDE_PATH="$<TARGET_FILE:belka-ide>")
add_dependencies(tst_mcp belka-mcp belka-ide)
