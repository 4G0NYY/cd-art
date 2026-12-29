#pragma once
#include <QWidget>
class CDPreview : public QWidget {
    Q_OBJECT
public:
    CDPreview();
    void setArt(QImage art);
    QImage artwork(int size) const;
    int zoom = 100, contrast = 100, rotation = 0;
    bool invert = false;
    double inner = 25, outer = 58;
    QPointF offset;

private:
    QImage source;
    QPointF last;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
signals:
    void zoomRequested(int value);
};
QImage pattern(int index);
