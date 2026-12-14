cmake_minimum_required(VERSION 3.19)

project(StandardSiteWriter LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Network
)

# ユニットテストからも使う処理
add_library(StandardSiteWriterCore STATIC
    blogclient.cpp
    blogclient.h
    blogcommands.cpp
    blogcommands.h
    blogrecords.cpp
    blogrecords.h
    sessionstore.cpp
    sessionstore.h
)

target_include_directories(StandardSiteWriterCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(StandardSiteWriterCore PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    HagoromoLib
)

add_executable(${PROJECT_NAME}
    main.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    StandardSiteWriterCore
)
