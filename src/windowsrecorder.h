#pragma once
#include <QString>

struct WindowsDisc {
    int capacity = 0;
    QString message;
};

WindowsDisc inspectWindowsDisc(QString drive);
QString writeWindowsDisc(QString drive, QString path, int sectors, int speed, bool data);
