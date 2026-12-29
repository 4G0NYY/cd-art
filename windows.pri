win32 {
    HEADERS += $$PWD/src/windowsrecorder.h
    SOURCES += $$PWD/src/windowsrecorder.cpp
    LIBS += -lole32 -loleaut32 -luuid -lshlwapi
    msvc:LIBS += -lcomsuppw
}
