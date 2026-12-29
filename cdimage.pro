TEMPLATE = app
TARGET = cd-art
QT += widgets concurrent
CONFIG += c++20
HEADERS += src/cdpreview.h src/converter.h src/mainwindow.h src/disc.h
SOURCES += src/cdpreview.cpp src/converter.cpp src/mainwindow.cpp src/main.cpp src/disc.cpp src/jobs.cpp
