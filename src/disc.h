#pragma once
#include "anglecurve.h"
#include <QString>
#include <optional>
struct Geometry {
    double first, delta, radius;
    AngleCurve curve{};
    double outer(int sectors) const;
};
std::optional<Geometry> measurement(const QByteArray &json, const QByteArray &correction = {});
int blankCapacity(const QString &report);
bool isDataCd(const QByteArray &info);
