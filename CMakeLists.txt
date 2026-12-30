cmake_minimum_required(VERSION 3.19)
project(HagoromoProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# set(HAGOROMO_LAYOUT_TEST ON)

# Qtのデプロイ用スクリプト(qt_generate_deploy_qml_app_script)がQMLのデプロイ関数を
# 利用できるように、サブディレクトリより先にトップレベルで読み込んでおく
find_package(Qt6 REQUIRED COMPONENTS Core Qml)

enable_testing()
include(CTest)
add_subdirectory(lib)
add_subdirectory(app)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_subdirectory(tests)
    add_subdirectory(tools)
endif()
