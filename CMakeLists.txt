
cmake_minimum_required(VERSION 3.21)

project(nBot VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK environment variable is missing")
endif()

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/core.cpp
    src/nbot_ui.cpp
    shared/nbm.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_subdirectory(
    $ENV{GEODE_SDK}
    ${CMAKE_CURRENT_BINARY_DIR}/geode
)

setup_geode_mod(${PROJECT_NAME})

CPMAddPackage("gh:matcool/gd-imgui-cocos#1ed2f93")

target_link_libraries(${PROJECT_NAME} imgui-cocos) 
