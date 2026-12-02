cmake_minimum_required(VERSION 3.21)

project(lemonyde
    VERSION 2.0.0
    DESCRIPTION "Qt bootstrapper and FastFlag editor for Mocktail"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Svg Concurrent)

add_executable(lemonyde
    src/main.cpp
    src/mainwindow.cpp
    src/homepage.cpp
    src/fflagspage.cpp
    src/texturespage.cpp
    src/settingspage.cpp
    src/advancedpage.cpp
    src/aboutpage.cpp
    src/ui.cpp
    src/backend.cpp
    src/resources.qrc
)

target_link_libraries(lemonyde PRIVATE
    Qt6::Widgets
    Qt6::Svg
    Qt6::Concurrent
)

install(TARGETS lemonyde RUNTIME DESTINATION bin)
install(FILES AppDir/lemonyde.desktop DESTINATION share/applications)
install(FILES assets/lemonyde.svg DESTINATION share/icons/hicolor/scalable/apps)
