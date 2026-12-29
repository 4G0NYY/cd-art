#pragma once
#include <QString>
#include <optional>
struct Geometry {
    double first, delta, radius;
    double outer(int sectors) const;
};
std::optional<Geometry> measurement(const QByteArray &json);
int blankCapacity(const QString &report);
