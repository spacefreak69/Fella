#pragma once

#include <QHash>
#include <QPixmap>
#include <QSize>
#include <QString>

#include <stdexcept>

#include "config.h"

namespace fella {

class AssetsError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

QString colorsDir();

class Assets {
public:
    // An empty directory means load the sprites embedded as Qt resources.
    Assets(QString directory, int scale);

    const QString& directory() const { return directory_; }
    int scale() const { return scale_; }

    void reload();
    void setScale(int scale);

    QPixmap pixmap(const QString& state) const;
    QSize size(const QString& state) const;
    QSize baseSize(const QString& state = PINK_STATE) const;

private:
    QString pathFor(const QString& state) const;
    void rescale();

    QString directory_;
    int scale_;
    QHash<QString, QPixmap> sources_;
    QHash<QString, QPixmap> scaled_;
};

}  // namespace fella
