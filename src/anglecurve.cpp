#include "anglecurve.h"
#include <QJsonArray>
#include <algorithm>
#include <cmath>
#include <numbers>

std::optional<AngleCurve> AngleCurve::parse(QJsonObject spline) {
    AngleCurve curve;
    int k = spline["k"].toInt();
    auto t = spline["t"].toArray();
    auto c = spline["c"].toArray();
    int count = t.size() - k - 1;
    if (k < 3 || k > 5 || count <= k || c.size() < count)
        return {};
    curve.degree = k;
    for (auto value : t) {
        if (!value.isDouble() || value.toDouble() < 0 || value.toDouble() > 60)
            return {};
        curve.knots.append(value.toDouble());
    }
    if (!std::is_sorted(curve.knots.begin(), curve.knots.end()) ||
        curve.knots.first() != curve.knots[k] || curve.knots.last() != curve.knots[count])
        return {};
    for (int i = 0; i < count; ++i) {
        if (!c[i].isDouble() || !std::isfinite(c[i].toDouble() * std::numbers::pi) ||
            curve.knots[i] >= curve.knots[i + k + 1])
            return {};
        curve.coefficients.append(c[i].toDouble());
    }
    return curve;
}

QJsonObject AngleCurve::json() const {
    QJsonArray t, c;
    for (double x : knots)
        t.append(x);
    for (double x : coefficients)
        c.append(x);
    return {{"k", degree}, {"t", t}, {"c", c}};
}

double AngleCurve::degrees(double radius) const {
    if (empty())
        return 0;
    if (radius <= knots.first())
        return coefficients.first();
    if (radius >= knots.last())
        return coefficients.last();
    // de Boor evaluates only the coefficients that overlap this radius.
    int span = std::upper_bound(knots.begin(), knots.end(), radius) - knots.begin() - 1;
    double d[6];
    for (int i = 0; i <= degree; ++i)
        d[i] = coefficients[span - degree + i];
    for (int level = 1; level <= degree; ++level) {
        for (int i = degree; i >= level; --i) {
            int j = span - degree + i;
            double weight = (radius - knots[j]) / (knots[j + degree + 1 - level] - knots[j]);
            d[i] = std::lerp(d[i - 1], d[i], weight);
        }
    }
    return d[degree];
}
