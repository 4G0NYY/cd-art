// A tool for burning visible pictures on a compact disc surface
// Copyright (C) 2008-2022 arduinocelentano

// This program is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
// without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// See the GNU General Public License for more details.

// You should have received a copy of the GNU General Public License along with this program.
// If not, see <https://www.gnu.org/licenses/>.

#include "mainwindow.h"
#include <QApplication>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("CD-Art");
    app.setApplicationName("CD Art");
    app.setStyle("Fusion");
    MainWindow win;
    win.show();
    return app.exec();
}
