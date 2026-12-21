cmake_minimum_required(VERSION 3.16)
project(MapEditor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL3 CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)
find_package(SDL3_ttf CONFIG REQUIRED)

set(MAPEDIT_SOURCES
    main.cpp Manager.cpp Config.cpp MapFile.cpp InputDialog.cpp HelpWindow.cpp Waypoints.cpp WinMenu.cpp)

add_executable(MapEditor WIN32 ${MAPEDIT_SOURCES})
target_link_libraries(MapEditor PRIVATE SDL3_image::SDL3_image SDL3_ttf::SDL3_ttf SDL3::SDL3)

if(MSVC)
    target_compile_options(MapEditor PRIVATE /W3 /utf-8)
else()
    target_compile_options(MapEditor PRIVATE -Wall -Wextra)
endif()

# Put the config and font next to the program
add_custom_command(TARGET MapEditor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/Configuration.xml ${CMAKE_SOURCE_DIR}/GOTHIC.TTF $<TARGET_FILE_DIR:MapEditor>)
