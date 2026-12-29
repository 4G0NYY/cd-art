TEMPLATE = app
TARGET = cd-art-tests
QT += testlib widgets concurrent
CONFIG += c++20
SOURCES = ../src/anglecurve.cpp ../src/cdpreview.cpp ../src/converter.cpp ../src/disc.cpp ../src/jobs.cpp ../src/mainwindow.cpp test.cpp
HEADERS = ../src/cdpreview.h
RESOURCES += ../profiles.qrc
include(../windows.pri)
