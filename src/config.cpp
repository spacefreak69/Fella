#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <optional>
#include <set>

namespace fella {
namespace {

int clampInt(double value, int low, int high, int fallback) {
    if (!std::isfinite(value)) {
        return fallback;
    }
    return static_cast<int>(std::clamp(std::trunc(value), static_cast<double>(low),
                                       static_cast<double>(high)));
}

double clampDouble(double value, double low, double high, double fallback) {
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(value, low, high);
}

std::optional<int> jsonToInt(const QJsonValue& value) {
    if (value.isBool()) {
        return value.toBool() ? 1 : 0;
    }
    if (value.isDouble()) {
        return static_cast<int>(std::trunc(value.toDouble()));
    }
    if (value.isString()) {
        bool ok = false;
        const int parsed = value.toString().toInt(&ok);
        if (ok) {
            return parsed;
        }
    }
    return std::nullopt;
}

std::optional<double> jsonToDouble(const QJsonValue& value) {
    if (value.isBool()) {
        return value.toBool() ? 1.0 : 0.0;
    }
    if (value.isDouble()) {
        return value.toDouble();
    }
    if (value.isString()) {
        bool ok = false;
        const double parsed = value.toString().toDouble(&ok);
        if (ok) {
            return parsed;
        }
    }
    return std::nullopt;
}

// Python's bool(value) truthiness for JSON values.
bool jsonTruthy(const QJsonValue& value) {
    switch (value.type()) {
        case QJsonValue::Null:
            return false;
        case QJsonValue::Bool:
            return value.toBool();
        case QJsonValue::Double:
            return value.toDouble() != 0.0;
        case QJsonValue::String:
            return !value.toString().isEmpty();
        case QJsonValue::Array:
            return !value.toArray().isEmpty();
        case QJsonValue::Object:
            return !value.toObject().isEmpty();
        case QJsonValue::Undefined:
            return false;
    }
    return false;
}

template <typename T>
void applyInt(const QJsonObject& data, const QString& key, T& target, const T& fallback,
              int low, int high) {
    if (!data.contains(key)) {
        return;
    }
    const auto parsed = jsonToInt(data.value(key));
    target = static_cast<T>(clampInt(parsed.value_or(static_cast<double>(fallback)), low, high,
                                     static_cast<int>(fallback)));
}

template <typename T>
void applyDouble(const QJsonObject& data, const QString& key, T& target, const T& fallback,
                 double low, double high) {
    if (!data.contains(key)) {
        return;
    }
    const auto parsed = jsonToDouble(data.value(key));
    target = static_cast<T>(clampDouble(parsed.value_or(static_cast<double>(fallback)), low,
                                        high, static_cast<double>(fallback)));
}

void applyBool(const QJsonObject& data, const QString& key, bool& target,
               const bool& fallback) {
    if (!data.contains(key)) {
        return;
    }
    target = jsonTruthy(data.value(key));
    Q_UNUSED(fallback);
}

}  // namespace

Config Config::fromJson(const QJsonObject& data) {
    Config cfg;
    const Config defaults;

    applyInt(data, "scale", cfg.scale, defaults.scale, 1, 8);
    applyInt(data, "fps", cfg.fps, defaults.fps, 15, 144);
    applyDouble(data, "wander_speed_px_s", cfg.wander_speed_px_s,
                defaults.wander_speed_px_s, 5.0, 500.0);
    applyDouble(data, "idle_min_s", cfg.idle_min_s, defaults.idle_min_s, 0.0, 600.0);
    applyDouble(data, "idle_max_s", cfg.idle_max_s, defaults.idle_max_s, 0.0, 600.0);
    applyDouble(data, "mood_interval_min_s", cfg.mood_interval_min_s,
                defaults.mood_interval_min_s, 1.0, 3600.0);
    applyDouble(data, "mood_interval_max_s", cfg.mood_interval_max_s,
                defaults.mood_interval_max_s, 1.0, 3600.0);
    applyInt(data, "clicks_for_pink", cfg.clicks_for_pink, defaults.clicks_for_pink, 1, 50);
    applyDouble(data, "click_window_s", cfg.click_window_s, defaults.click_window_s, 0.2, 60.0);
    applyDouble(data, "pink_duration_s", cfg.pink_duration_s, defaults.pink_duration_s, 0.5,
                300.0);
    applyBool(data, "always_on_top", cfg.always_on_top, defaults.always_on_top);
    applyBool(data, "seek_doom", cfg.seek_doom, defaults.seek_doom);
    applyBool(data, "fullscreen_overlay", cfg.fullscreen_overlay, defaults.fullscreen_overlay);
    applyDouble(data, "tracker_poll_interval_s", cfg.tracker_poll_interval_s,
                defaults.tracker_poll_interval_s, 0.25, 30.0);

    if (data.contains("doom_processes")) {
        const QJsonValue value = data.value("doom_processes");
        if (value.isArray()) {
            QStringList names;
            for (const QJsonValue& item : value.toArray()) {
                names.append(item.toVariant().toString());
            }
            cfg.doom_processes = std::move(names);
        } else {
            cfg.doom_processes = defaults.doom_processes;
        }
    }

    return cfg.normalize();
}

Config& Config::normalize() {
    const Config defaults;
    scale = clampInt(scale, 1, 8, defaults.scale);
    fps = clampInt(fps, 15, 144, defaults.fps);
    wander_speed_px_s = clampDouble(wander_speed_px_s, 5.0, 500.0, defaults.wander_speed_px_s);
    idle_min_s = clampDouble(idle_min_s, 0.0, 600.0, defaults.idle_min_s);
    idle_max_s = clampDouble(idle_max_s, 0.0, 600.0, defaults.idle_max_s);
    if (idle_max_s < idle_min_s) {
        std::swap(idle_min_s, idle_max_s);
    }
    mood_interval_min_s =
        clampDouble(mood_interval_min_s, 1.0, 3600.0, defaults.mood_interval_min_s);
    mood_interval_max_s =
        clampDouble(mood_interval_max_s, 1.0, 3600.0, defaults.mood_interval_max_s);
    if (mood_interval_max_s < mood_interval_min_s) {
        std::swap(mood_interval_min_s, mood_interval_max_s);
    }
    clicks_for_pink = clampInt(clicks_for_pink, 1, 50, defaults.clicks_for_pink);
    click_window_s = clampDouble(click_window_s, 0.2, 60.0, defaults.click_window_s);
    pink_duration_s = clampDouble(pink_duration_s, 0.5, 300.0, defaults.pink_duration_s);
    tracker_poll_interval_s =
        clampDouble(tracker_poll_interval_s, 0.25, 30.0, defaults.tracker_poll_interval_s);
    always_on_top = jsonTruthy(QJsonValue(always_on_top));
    seek_doom = jsonTruthy(QJsonValue(seek_doom));
    fullscreen_overlay = jsonTruthy(QJsonValue(fullscreen_overlay));

    std::set<QString> seen;
    QStringList processes;
    for (QString name : doom_processes) {
        name = name.trimmed();
        const QString key = name.toLower();
        if (name.isEmpty() || seen.contains(key)) {
            continue;
        }
        seen.insert(key);
        processes.append(name);
    }
    doom_processes = processes.isEmpty() ? defaults.doom_processes : processes;
    return *this;
}

QJsonObject Config::toJson() const {
    return QJsonObject{
        {"scale", scale},
        {"fps", fps},
        {"wander_speed_px_s", wander_speed_px_s},
        {"idle_min_s", idle_min_s},
        {"idle_max_s", idle_max_s},
        {"mood_interval_min_s", mood_interval_min_s},
        {"mood_interval_max_s", mood_interval_max_s},
        {"clicks_for_pink", clicks_for_pink},
        {"click_window_s", click_window_s},
        {"pink_duration_s", pink_duration_s},
        {"always_on_top", always_on_top},
        {"seek_doom", seek_doom},
        {"fullscreen_overlay", fullscreen_overlay},
        {"tracker_poll_interval_s", tracker_poll_interval_s},
        {"doom_processes", QJsonArray::fromStringList(doom_processes)},
    };
}

QByteArray Config::toJsonText() const {
    // Matches Python's json.dumps(asdict(config), indent=2) + "\n": field order preserved.
    const QJsonObject object = toJson();
    const QStringList keys = {
        "scale",
        "fps",
        "wander_speed_px_s",
        "idle_min_s",
        "idle_max_s",
        "mood_interval_min_s",
        "mood_interval_max_s",
        "clicks_for_pink",
        "click_window_s",
        "pink_duration_s",
        "always_on_top",
        "seek_doom",
        "fullscreen_overlay",
        "tracker_poll_interval_s",
        "doom_processes",
    };
    QByteArray out = "{\n";
    for (qsizetype i = 0; i < keys.size(); ++i) {
        const QJsonValue value = object.value(keys.at(i));
        QByteArray item;
        const QString key = keys.at(i);
        const bool isIntField = key == "scale" || key == "fps" || key == "clicks_for_pink";
        if (key == "doom_processes") {
            // Match Python's multi-line json.dumps(indent=2) array layout.
            const QJsonArray array = value.toArray();
            out += "  \"doom_processes\": [\n";
            for (qsizetype j = 0; j < array.size(); ++j) {
                const QByteArray encoded = QJsonDocument(
                    QJsonObject{{"v", array.at(j)}}).toJson(QJsonDocument::Compact);
                out += "    " + encoded.mid(5, encoded.size() - 6);
                if (j + 1 < array.size()) {
                    out += ',';
                }
                out += '\n';
            }
            out += "  ]";
        } else {
            if (value.isDouble() && !isIntField) {
                // Match Python json.dumps float formatting (e.g. 70.0 rather than 70).
                QString text = QString::number(value.toDouble(), 'g', 17);
                if (!text.contains('.') && !text.contains('e') && !text.contains('E')) {
                    text += ".0";
                }
                item = text.toUtf8();
            } else {
                const QByteArray encoded =
                    QJsonDocument(QJsonObject{{"v", value}}).toJson(QJsonDocument::Compact);
                // Strip the surrounding {"v": ...}.
                item = encoded.mid(5, encoded.size() - 6);
            }
            out += "  \"" + key.toUtf8() + "\": " + item;
        }
        if (i + 1 < keys.size()) {
            out += ',';
        }
        out += '\n';
    }
    out += "}\n";
    return out;
}

QString configDir() {
#ifdef Q_OS_WIN
    // platformdirs uses the roaming AppData directory on Windows.
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#else
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
#endif
}

QString configPath() {
    const QByteArray override = qgetenv("FELLA_CONFIG");
    if (!override.isEmpty()) {
        return QString::fromLocal8Bit(override);
    }
    return configDir() + "/config.json";
}

Config loadConfig(const QString& path) {
    const QString target = path.isEmpty() ? configPath() : path;
    QFile file(target);
    if (!file.open(QIODevice::ReadOnly)) {
        const Config cfg;
        try {
            saveConfig(cfg, target);
        } catch (const std::exception&) {
            // Best-effort default config creation, matching Python's behaviour.
        }
        return cfg;
    }
    const QByteArray raw = file.readAll();
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "Could not read config" << target << error.errorString()
                   << "; using defaults";
        return Config{};
    }
    return Config::fromJson(doc.object());
}

void saveConfig(const Config& config, const QString& path) {
    const QString target = path.isEmpty() ? configPath() : path;
    const QFileInfo info(target);
    if (!QDir().mkpath(info.absolutePath())) {
        throw std::runtime_error("Could not create config directory: " +
                                 info.absolutePath().toStdString());
    }
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly)) {
        throw std::runtime_error("Could not open config for writing: " +
                                 target.toStdString() + ": " +
                                 file.errorString().toStdString());
    }
    const QByteArray payload = config.toJsonText();
    if (file.write(payload) != payload.size() || !file.commit()) {
        throw std::runtime_error("Could not write config: " + target.toStdString() + ": " +
                                 file.errorString().toStdString());
    }
}

}  // namespace fella
