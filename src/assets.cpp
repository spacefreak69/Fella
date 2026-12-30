#include "assets.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>

namespace fella {

QString colorsDir() {
    const QByteArray override = qgetenv("FELLA_COLORS");
    if (!override.isEmpty()) {
        return QString::fromLocal8Bit(override);
    }
    return {};  // Qt resource system (:/colors)
}

Assets::Assets(QString directory, int scale)
    : directory_(std::move(directory)), scale_(std::max(1, scale)) {
    reload();
}

QString Assets::pathFor(const QString& state) const {
    if (directory_.isEmpty()) {
        return QString(":/colors/%1.png").arg(state);
    }
    return QDir(directory_).filePath(state + ".png");
}

void Assets::reload() {
    QStringList missing;
    QHash<QString, QPixmap> loaded;
    for (const QString& state : STATES) {
        const QString path = pathFor(state);
        QPixmap pixmap(path);
        if (pixmap.isNull()) {
            missing.append(QFileInfo(path).fileName());
            continue;
        }
        loaded.insert(state, std::move(pixmap));
    }
    if (!missing.isEmpty()) {
        const QString location = directory_.isEmpty() ? QString(":/colors") : directory_;
        throw AssetsError(("Missing or unreadable sprite(s) in " + location + ": " +
                           missing.join(", "))
                              .toStdString());
    }
    sources_ = std::move(loaded);
    rescale();
}

void Assets::setScale(int scale) {
    scale = std::max(1, scale);
    if (scale == scale_) {
        return;
    }
    scale_ = scale;
    rescale();
}

void Assets::rescale() {
    scaled_.clear();
    for (auto it = sources_.constBegin(); it != sources_.constEnd(); ++it) {
        const QPixmap& source = it.value();
        scaled_.insert(it.key(),
                       source.scaled(source.width() * scale_, source.height() * scale_,
                                     Qt::IgnoreAspectRatio, Qt::FastTransformation));
    }
}

QPixmap Assets::pixmap(const QString& state) const {
    const auto it = scaled_.constFind(state);
    if (it != scaled_.constEnd()) {
        return it.value();
    }
    return scaled_.value(BASE_STATES.first());
}

QSize Assets::size(const QString& state) const {
    return pixmap(state).size();
}

QSize Assets::baseSize(const QString& state) const {
    const QPixmap pixmap = sources_.value(state);
    return QSize(pixmap.width(), pixmap.height());
}

}  // namespace fella
