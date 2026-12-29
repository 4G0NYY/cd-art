#pragma once
#include "disc.h"
#include <QImage>
#include <QPromise>
void renderTrack(QPromise<QString> &job, QImage image, Geometry geometry, int sectors, bool noise,
                 QString path, QSysInfo::Endian order);
