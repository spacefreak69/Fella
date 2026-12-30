#pragma once

#include <QString>
#include <QStringList>
#include <QJsonObject>

namespace fella {

inline constexpr const char* APP_NAME = "fella";
inline const QStringList BASE_STATES = {"red", "green", "blue", "white", "slate"};
inline const QString PINK_STATE = "pink";
inline const QStringList STATES = BASE_STATES + QStringList{PINK_STATE};

inline const QStringList DEFAULT_DOOM_PROCESSES = {
    "uzdoom.exe",
    "chocolate-doom.exe",
    "crispy-doom.exe",
    "dsda-doom.exe",
    "prboom-plus.exe",
    "gzdoom.exe",
};

struct Config {
    int scale = 3;
    int fps = 60;
    double wander_speed_px_s = 70.0;
    double idle_min_s = 3.0;
    double idle_max_s = 10.0;
    double mood_interval_min_s = 30.0;
    double mood_interval_max_s = 120.0;
    int clicks_for_pink = 5;
    double click_window_s = 2.0;
    double pink_duration_s = 6.0;
    bool always_on_top = true;
    bool seek_doom = true;
    bool fullscreen_overlay = false;
    double tracker_poll_interval_s = 1.5;
    QStringList doom_processes = DEFAULT_DOOM_PROCESSES;

    static Config fromJson(const QJsonObject& data);
    Config& normalize();
    QJsonObject toJson() const;
    QByteArray toJsonText() const;
};

QString configDir();
QString configPath();
Config loadConfig(const QString& path = {});
void saveConfig(const Config& config, const QString& path = {});

}  // namespace fella
