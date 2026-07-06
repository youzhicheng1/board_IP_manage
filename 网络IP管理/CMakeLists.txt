cmake_minimum_required(VERSION 3.16)
project(networkipmanager VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui Network PrintSupport)

# 可选: libssh2 / libusb (Phase 3–4 启用)
# find_package(PkgConfig)
# pkg_check_modules(LIBUSB libusb-1.0)
# pkg_check_modules(LIBSSH2 libssh2)

set(SOURCES
    main.cpp
    mainwindow.cpp

    # Services
    services/devicemanager.cpp
    services/monitorservice.cpp
    services/historyservice.cpp

    # Connectors
    connectors/adbconnector.cpp

    # UI components
    ui/devicetablemodel.cpp
    ui/devicedetailpanel.cpp
    ui/filterbar.cpp
    ui/historypanel.cpp
)

set(HEADERS
    mainwindow.h

    # Models
    models/deviceinfo.h

    # Services
    services/devicemanager.h
    services/monitorservice.h
    services/historyservice.h

    # Connectors
    connectors/adbconnector.h

    # UI components
    ui/devicetablemodel.h
    ui/devicedetailpanel.h
    ui/filterbar.h
    ui/historypanel.h
)

qt_add_executable(networkipmanager
    ${SOURCES}
    ${HEADERS}
)

target_include_directories(networkipmanager PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(networkipmanager PRIVATE
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::PrintSupport
)

# 可选 libs (Phase 3–4 启用)
# if(LIBUSB_FOUND)
#     target_include_directories(networkipmanager PRIVATE ${LIBUSB_INCLUDE_DIRS})
#     target_link_libraries(networkipmanager PRIVATE ${LIBUSB_LIBRARIES})
# endif()
# if(LIBSSH2_FOUND)
#     target_include_directories(networkipmanager PRIVATE ${LIBSSH2_INCLUDE_DIRS})
#     target_link_libraries(networkipmanager PRIVATE ${LIBSSH2_LIBRARIES})
# endif()
