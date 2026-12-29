// Based on CDImage by arduinocelentano, Copyright (C) 2008-2022
#include "cdpreview.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <cmath>

QImage pattern(int index) {
    QImage image(3000, 3000, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setWindow(-600, -600, 1200, 1200);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    if (index == 1) {
        for (int i = 0; i < 36; ++i) {
            p.drawPie(-600, -600, 1200, 1200, 0, 5 * 16);
            p.rotate(10);
        }
    } else if (index == 2) {
        for (int r = 600; r > 0; r -= 20) {
            p.setBrush(r % 40 ? Qt::white : Qt::black);
            p.drawEllipse(QPoint(), r, r);
        }
    } else {
        QRandomGenerator rng(54);
        p.drawRect(-600, -600, 1200, 1200);
        p.setBrush(Qt::white);
        for (int i = 0; i < 520; ++i) {
            int r = rng.bounded(1, 4);
            p.drawEllipse(QPoint(rng.bounded(-600, 600), rng.bounded(-600, 0)), r, r);
        }
        p.drawEllipse(QPoint(90, -350), 143, 143);
        for (int i = 0; i < 11; ++i)
            p.fillRect(-60, -365 + i * 16, 300, 2 + i, Qt::black);
        for (int j = 0; j < 3; ++j) {
            QPolygonF ridge;
            double rough = 0;
            for (int x = -620; x <= 620; x += 3) {
                rough = rough * .94 + rng.bounded(-8, 9);
                double y = -120 + j * 95 - 115 * std::sin(.006 * x + j * 3) -
                           45 * std::cos(.026 * x + j) + rough;
                ridge << QPointF(x, y);
            }
            ridge << QPointF(620, 190) << QPointF(-620, 190);
            p.setBrush(j == 1 ? Qt::black : Qt::white);
            p.drawPolygon(ridge);
        }
        p.fillRect(-600, 185, 1200, 415, Qt::black);
        for (int i = 0; i < 44; ++i) {
            int y = 188 + i * 10;
            int w = rng.bounded(45, 160);
            p.fillRect(90 - w, y, w * 2, 6, Qt::white);
            for (int j = 0; j < 9; ++j)
                p.fillRect(rng.bounded(-590, 590), y, rng.bounded(8, 120), rng.bounded(1, 5), Qt::white);
        }
    }
    p.end();
    return image;
}

CDPreview::CDPreview() {
    setMinimumSize(320, 320);
    setCursor(Qt::OpenHandCursor);
    setArt(pattern(0));
}
void CDPreview::setArt(QImage art) {
    source = art;
    offset = {};
    update();
}
QImage CDPreview::artwork(int size) const {
    QImage img(size, size, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(size * (QPointF(.5, .5) + offset));
    p.rotate(rotation);
    double scale = size * zoom * .01 / qMax(source.width(), source.height());
    p.scale(scale, scale);
    p.drawImage(QPointF(-source.width() * .5, -source.height() * .5), source);
    p.end();
    img = img.convertToFormat(QImage::Format_Grayscale8);
    for (int y = 0; y < size; y++) {
        auto row = img.scanLine(y);
        for (int x = 0; x < size; ++x) {
            int gray = qBound(0, 128 + (row[x] - 128) * contrast / 100, 255);
            row[x] = invert ? 255 - gray : gray;
        }
    }
    return img;
}
void CDPreview::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    int size = qMin(width(), height()) - 32;
    p.translate(width() * .5, height() * .5);
    p.scale(size / 1200., size / 1200.);
    QConicalGradient foil(0, 0, 35);
    foil.setColorAt(0, QColor("#a9adc7"));
    foil.setColorAt(.14, QColor("#e2f8fc"));
    foil.setColorAt(.28, QColor("#878baa"));
    foil.setColorAt(.48, QColor("#d3c3fe"));
    foil.setColorAt(.6, QColor("#fafcff"));
    foil.setColorAt(.8, QColor("#8cdedb"));
    foil.setColorAt(1, QColor("#a9adc7"));
    p.setPen(Qt::NoPen);
    p.setBrush(foil);
    p.drawEllipse(QPoint(), 600, 600);
    QPainterPath mask;
    mask.addEllipse(QPointF(), outer * 10, outer * 10);
    mask.addEllipse(QPointF(), inner * 10, inner * 10);
    p.setClipPath(mask);
    p.setOpacity(.8);
    p.drawImage(QRect(-600, -600, 1200, 1200), artwork(size));
    p.setClipping(false);
    p.setOpacity(1);
    p.setPen(QPen(QColor("#dde4f9"), 2));
    p.setBrush(QColor(22, 24, 38, 210));
    p.drawEllipse(QPointF(), inner * 10 - 6, inner * 10 - 6);
    p.setBrush(foil);
    p.drawEllipse(QPoint(), 162, 162);
    p.setBrush(QColor("#232433"));
    p.drawEllipse(QPoint(), 150, 150);
    p.setBrush(QColor("#101118"));
    p.drawEllipse(QPoint(), 75, 75);
}
void CDPreview::mousePressEvent(QMouseEvent *e) { last = e->position(); }
void CDPreview::mouseMoveEvent(QMouseEvent *e) {
    offset += (e->position() - last) / (qMin(width(), height()) - 32);
    last = e->position();
    update();
}
void CDPreview::mouseDoubleClickEvent(QMouseEvent *) {
    offset = {};
    update();
}
void CDPreview::wheelEvent(QWheelEvent *e) { emit zoomRequested(zoom + e->angleDelta().y() / 12); }
