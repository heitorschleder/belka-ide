add_executable(belka-terminal-demo terminal_demo.cpp)
target_link_libraries(belka-terminal-demo PRIVATE belka_terminal)

add_executable(belka-diff-demo diff_demo.cpp)
target_link_libraries(belka-diff-demo PRIVATE belka_diff)
