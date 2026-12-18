QT       += core gui network widgets
CONFIG   += c++11
TARGET    = ChatServer
TEMPLATE  = app
DEFINES  += QT_DEPRECATED_WARNINGS

SOURCES += main.cpp \
           serverwidget.cpp \
           clientsession.cpp \
           logtask.cpp

HEADERS += serverwidget.h \
           clientsession.h \
           logtask.h
