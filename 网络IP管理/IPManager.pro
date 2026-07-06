QT       += core gui widgets network printsupport

TARGET    = networkipmanager
TEMPLATE  = app

CONFIG   += c++17

INCLUDEPATH += . \
               models \
               services \
               connectors \
               ui

SOURCES  += main.cpp \
            mainwindow.cpp \
            services/devicemanager.cpp \
            services/monitorservice.cpp \
            services/historyservice.cpp \
            connectors/adbconnector.cpp \
            ui/devicetablemodel.cpp \
            ui/devicedetailpanel.cpp \
            ui/filterbar.cpp \
            ui/historypanel.cpp

HEADERS  += mainwindow.h \
            models/deviceinfo.h \
            services/devicemanager.h \
            services/monitorservice.h \
            services/historyservice.h \
            connectors/adbconnector.h \
            ui/devicetablemodel.h \
            ui/devicedetailpanel.h \
            ui/filterbar.h \
            ui/historypanel.h
