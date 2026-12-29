#include "disc.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>
#include <numbers>

double Geometry::outer(int sectors) const {
    double a = first - delta / 2;
    double turns = (std::sqrt(a * a + 2 * delta * 2352 * sectors) - a) / delta;
    return radius * (1 + turns * delta / a);
}

std::optional<Geometry> measurement(const QByteArray &json, const QByteArray &correction) {
    auto root = QJsonDocument::fromJson(json).object();
    auto fit = root["fit"].toObject();
    if (root["simulated"].toBool() || root.contains("stopped") || fit["media"] != "cd" ||
        fit["track"] == "audio" || fit["completion_status"] != "target_reached")
        return {};
    constexpr double scale = 2 * std::numbers::pi * 24 / 588;
    double delta = scale * fit["v"].toDouble();
    double first = scale * fit["u"].toDouble() + delta / 2;
    double radius = fit["r0_mm_at_bit"].toDouble();
    if (first < 18000 || first > 30000 || delta < 0.8 || delta > 2 || radius < 22 || radius > 28)
        return {};
    if (!fit["varying_pitch"].toBool() && !fit.contains("correction_file") &&
        !fit.contains("correction_validation"))
        return Geometry{first, delta, radius};

    auto doc = QJsonDocument::fromJson(correction).object();
    auto source = doc["geo_fit"].toObject();
    auto bounds = doc["radius_valid_mm"].toArray();
    auto spline = doc["spline"].toObject();
    auto knots = spline["t"].toArray();
    if (fit["correction_file"] != "correction.json" || doc["kind"] != "angle-correction" ||
        source["u"] != fit["u"] || source["v"] != fit["v"] ||
        doc["validation"].toObject()["independent_checks"].toInt() < 1 ||
        doc["validation"] != fit["correction_validation"] || bounds.size() != 2 || knots.isEmpty() ||
        bounds.first() != knots.first() || bounds.last() != knots.last())
        return {};
    auto curve = AngleCurve::parse(spline);
    if (!curve)
        return {};
    return Geometry{first, delta, radius, *curve};
}

int blankCapacity(const QString &report) {
    auto field = [&](QString key) {
        return QRegularExpression("^" + key + ":[ \\t]*([^\\r\\n]+)",
                                  QRegularExpression::MultilineOption)
            .match(report)
            .captured(1)
            .trimmed();
    };
    QString type = field("Mounted media type");
    if ((type != "CD-R" && type != "CD-RW") || field("disk status") != "empty")
        return 0;
    return qMax(0, field("Remaining writable size").toInt());
}

bool isDataCd(const QByteArray &info) {
    const auto root = QJsonDocument::fromJson(info).object();
    const auto type = root["configuration"]["parsed"]["current_profile_name"].toString();
    if (type != "CD-R" && type != "CD-RW" && type != "CD-ROM")
        return false;
    const auto tracks = root["toc"]["parsed"]["tracks"].toArray();
    bool found = false;
    for (auto item : tracks) {
        const auto track = item.toObject();
        if (track["track"].toInt() == 170)
            continue;
        if (!track["data"].toBool() || track["track"].toInt() < 1)
            return false;
        found = true;
    }
    return found;
}
