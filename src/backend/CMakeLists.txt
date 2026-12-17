add_library(belka_backend STATIC
    agentbackend.h
    belkabackend.h belkabackend.cpp
    herdrimport.h herdrimport.cpp
    installedtools.h installedtools.cpp
)
target_include_directories(belka_backend PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(belka_backend PUBLIC Qt6::Core Qt6::Network belka_herdr belka_protocol)
