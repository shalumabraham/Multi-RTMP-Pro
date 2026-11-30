cmake_minimum_required(VERSION 3.24)
project(multi-rtmp-pro VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(libobs REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui)

add_library(multi-rtmp-pro MODULE
    src/plugin-main.cpp
    src/rtmp-dock.h
    src/rtmp-dock.cpp
)

target_link_libraries(multi-rtmp-pro PRIVATE
    OBS::libobs
    OBS::obs-frontend-api
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
)

set_target_properties(multi-rtmp-pro PROPERTIES PREFIX "")
