QT       += core gui network widgets
CONFIG   += c++11
TARGET    = ChatClient
TEMPLATE  = app
DEFINES  += QT_DEPRECATED_WARNINGS

SOURCES += main.cpp \
           clientwidget.cpp
HEADERS += clientwidget.h
