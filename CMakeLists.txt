cmake_minimum_required(VERSION 3.16)
project(multi-rtmp-pro VERSION 2.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

set(LIBOBS_INCLUDE_DIR "" CACHE PATH "Path to libobs headers")
set(LIBOBS_LIB "" CACHE FILEPATH "Path to obs library")
set(OBS_FRONTEND_LIB "" CACHE FILEPATH "Path to obs-frontend-api library")

file(GLOB_RECURSE PLUGIN_SOURCES
    "src/*.cpp"
    "src/*.c"
)

add_library(${PROJECT_NAME} MODULE ${PLUGIN_SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    src
    "${LIBOBS_INCLUDE_DIR}"
    "${CMAKE_SOURCE_DIR}/obs-headers"
    "${CMAKE_SOURCE_DIR}/obs-headers/libobs"
    "${CMAKE_SOURCE_DIR}/obs-headers/UI/obs-frontend-api"
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    "${LIBOBS_LIB}"
    "${OBS_FRONTEND_LIB}"
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    UNICODE
    _UNICODE
    PLUGIN_VERSION="0.7.4.5"
    PLUGIN_NAME="obs-multi-rtmp"
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /W3)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES PREFIX "")
