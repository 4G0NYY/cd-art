#include "disc.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>

double Geometry::outer(int sectors) const {
    double a = first - delta / 2;
    double turns = (std::sqrt(a * a + 2 * delta * 2352 * sectors) - a) / delta;
    return radius * (1 + turns * delta / first);
}

std::optional<Geometry> measurement(const QByteArray &json) {
    auto root = QJsonDocument::fromJson(json).object();
    auto fit = root["fit"].toObject();
    if (root["simulated"].toBool() || root.contains("stopped") || fit["media"] != "cd" ||
        fit["track"] == "audio" || fit["completion_status"] != "target_reached")
        return {};
    constexpr double scale = 2 * M_PI * 24 / 588;
    double delta = scale * fit["v"].toDouble();
    double first = scale * fit["u"].toDouble() + delta / 2;
    double radius = fit["r0_mm_at_bit"].toDouble();
    if (first < 18000 || first > 30000 || delta < 0.8 || delta > 2 || radius < 22 || radius > 28)
        return {};
    return Geometry{first, delta, radius};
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
