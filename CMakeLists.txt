cmake_minimum_required(VERSION 3.24)
project(leopard-dock VERSION 1.10.4 LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Quick Qml DBus)
find_package(LayerShellQt REQUIRED)

qt_standard_project_setup()

qt_add_executable(leopard-dock
    src/main.cpp
    src/appmodel.h
    src/appmodel.cpp
    src/desktopfile.h
    src/desktopfile.cpp
    src/dockconfig.h
    src/dockconfig.cpp
    src/dockcontroller.h
    src/dockcontroller.cpp
    src/processlauncher.h
    src/processlauncher.cpp
    src/themeiconprovider.h
    src/themeiconprovider.cpp
    resources.qrc
)

target_link_libraries(leopard-dock PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
    Qt6::DBus
    LayerShellQt::Interface
)

install(TARGETS leopard-dock RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/leopard-dock.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/leopard-dock-autostart.desktop
        DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/xdg/autostart)
install(FILES data/leopard-dock.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
