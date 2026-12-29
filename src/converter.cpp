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

// The implementation of this converter if mostly based on an opensource
// project created by a person with username [undefer]. Unfortunately I can't
// find her or his github or whatever repository.
// I acknowledge and am grateful to this developer for their contributions.

#include "converter.h"
#include <QSaveFile>
#include <cmath>
#include <numbers>
#include <random>

constexpr int D = 4;
const int delays[24] = {-24 * (3),
                        -24 * (1 * D + 2) + 1,
                        8 - 24 * (2 * D + 3),
                        8 - 24 * (3 * D + 2) + 1,
                        16 - 24 * (4 * D + 3),
                        16 - 24 * (5 * D + 2) + 1,
                        2 - 24 * (6 * D + 3),
                        2 - 24 * (7 * D + 2) + 1,
                        10 - 24 * (8 * D + 3),
                        10 - 24 * (9 * D + 2) + 1,
                        18 - 24 * (10 * D + 3),
                        18 - 24 * (11 * D + 2) + 1,

                        4 - 24 * (16 * D + 1),
                        4 - 24 * (17 * D) + 1,
                        12 - 24 * (18 * D + 1),
                        12 - 24 * (19 * D) + 1,
                        20 - 24 * (20 * D + 1),
                        20 - 24 * (21 * D) + 1,
                        6 - 24 * (22 * D + 1),
                        6 - 24 * (23 * D) + 1,
                        14 - 24 * (24 * D + 1),
                        14 - 24 * (25 * D) + 1,
                        22 - 24 * (26 * D + 1),
                        22 - 24 * (27 * D) + 1};
void renderTrack(QPromise<QString> &job, QImage image, Geometry geometry, int sectors, bool noise,
                 QString path, QSysInfo::Endian order) {
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly)) {
        job.addResult(output.errorString());
        return;
    }
    constexpr char tones[] = {'\x10', '\x21', '\x28', '\xAA'};
    constexpr int ringSize = 24 * 28 * 4;
    char ring[ringSize] = {};
    char sector[2352];
    int frame = ringSize - 24;
    int written = 0;
    int total = sectors * 2352;
    double end = 0;
    const double pitch = geometry.radius * geometry.delta / (geometry.first - geometry.delta / 2);
    std::minstd_rand random(1);
    job.setProgressRange(0, 100);
    for (int turn = 0; written < total; ++turn) {
        if (job.isCanceled())
            return;
        job.setProgressValue(int(100.0 * written / total));
        double length = geometry.first + turn * geometry.delta;
        end += length;
        int count = qMin(total, int(end)) - written;
        double radius = geometry.radius + turn * pitch;
        // Image rows increase downward. Disc-probe defines positive correction counterclockwise.
        double phase = -geometry.curve.degrees(radius) * std::numbers::pi / 180;
        double nextPhase = -geometry.curve.degrees(radius + pitch) * std::numbers::pi / 180;
        double angle = (2 * std::numbers::pi + nextPhase - phase) / length;
        double cs = std::cos(angle), sn = std::sin(angle);
        double x = 25 * radius * std::cos(phase), y = 25 * radius * std::sin(phase);
        for (int i = 0; i < count; ++i) {
            int px = int(1500 + x), py = int(1500 + y);
            int gray =
                (px >= 0 && py >= 0 && px < 3000 && py < 3000) ? image.constScanLine(py)[px] : 255;
            int threshold = noise ? int(random() % 85) : (turn % 17) * 5 + i % 5;
            int tone = gray / 85 + (gray % 85 > threshold);
            int byte = written % 24;
            ring[(frame + delays[byte] + ringSize) % ringSize] = tones[tone];
            if (byte == 23) {
                frame = (frame + 24) % ringSize;
                memcpy(sector + (written % 2352 - 23), ring + frame, 24);
            }
            if (++written % 2352 == 0) {
                // IMAPI2 expects headerless WAV samples. Exported raw CD audio is big-endian.
                if (order == QSysInfo::LittleEndian)
                    for (int j = 0; j < 2352; j += 2)
                        std::swap(sector[j], sector[j + 1]);
                if (output.write(sector, sizeof sector) != sizeof sector) {
                    job.addResult(output.errorString());
                    return;
                }
            }
            double next = x * cs - y * sn;
            y = x * sn + y * cs;
            x = next;
        }
    }
    job.addResult(output.commit() ? QString() : output.errorString());
}
