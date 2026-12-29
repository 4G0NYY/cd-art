#pragma once
#include <QJsonObject>
#include <QVector>
#include <optional>

class AngleCurve {
public:
    static std::optional<AngleCurve> parse(QJsonObject spline);
    QJsonObject json() const;
    double degrees(double radius) const;
    bool empty() const { return knots.isEmpty(); }

private:
    QVector<double> knots, coefficients;
    int degree = 0;
};
