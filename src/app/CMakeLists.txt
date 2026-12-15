add_executable(belka-ide
    main.cpp
    theme.h theme.cpp
    mainwindow.h mainwindow.cpp
)
target_link_libraries(belka-ide PRIVATE Qt6::Widgets belka_herdr belka_terminal belka_git belka_diff)
