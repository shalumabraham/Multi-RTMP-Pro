cmake_minimum_required(VERSION 3.24)
project(multi-rtmp-pro VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(APPLE)
    set(OPENGL_opengl_LIBRARY "")
    set(OPENGL_gl_LIBRARY "")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-undefined,dynamic_lookup")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-undefined,dynamic_lookup")
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui)

if(APPLE)
    set_target_properties(Qt6::Gui PROPERTIES INTERFACE_LINK_OPTIONS "")
endif()

add_library(multi-rtmp-pro MODULE
    src/plugin-main.cpp
    src/rtmp-dock.h
    src/rtmp-dock.cpp
)

target_include_directories(multi-rtmp-pro PRIVATE
    "${CMAKE_SOURCE_DIR}/obs-headers/libobs"
    "${CMAKE_SOURCE_DIR}/obs-headers/UI/obs-frontend-api"
)

if(WIN32)
    target_link_libraries(multi-rtmp-pro PRIVATE
        "${CMAKE_SOURCE_DIR}/obs-libs/obs.lib"
        "${CMAKE_SOURCE_DIR}/obs-libs/obs-frontend-api.lib"
        Qt6::Widgets Qt6::Core Qt6::Gui
    )
elseif(APPLE)
    target_link_libraries(multi-rtmp-pro PRIVATE
        Qt6::Widgets Qt6::Core Qt6::Gui
    )
endif()

set_target_properties(multi-rtmp-pro PROPERTIES PREFIX "")
