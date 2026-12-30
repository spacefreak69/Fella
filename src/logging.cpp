#include "logging.h"

#include "config.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace fella {
namespace {

constexpr qint64 MAX_LOG_BYTES = 512 * 1024;
constexpr int BACKUP_COUNT = 2;

class RotatingLogFile {
public:
    explicit RotatingLogFile(QString path) : path_(std::move(path)) {
        QDir().mkpath(QFileInfo(path_).absolutePath());
        rotateIfNeeded();
    }

    void write(const QByteArray& line) {
        if (!file_.isOpen()) {
            return;
        }
        if (file_.pos() + line.size() > MAX_LOG_BYTES) {
            rotateIfNeeded();
        }
        if (file_.isOpen()) {
            file_.write(line);
            file_.flush();
        }
    }

private:
    void rotateIfNeeded() {
        QFile current(path_);
        if (current.exists() && current.size() < MAX_LOG_BYTES) {
            if (!file_.isOpen()) {
                file_.setFileName(path_);
                if (!file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
                    return;
                }
            }
            return;
        }
        file_.close();
        for (int index = BACKUP_COUNT; index >= 1; --index) {
            const QString from = indexPath(path_, index - 1);
            const QString to = indexPath(path_, index);
            QFile::remove(to);
            if (QFile::exists(from)) {
                QFile::rename(from, to);
            }
        }
        QFile::remove(path_);
        file_.setFileName(path_);
        if (!file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            return;
        }
    }

    static QString indexPath(const QString& path, int index) {
        return index == 0 ? path : path + QString::number(index);
    }

    QString path_;
    QFile file_;
};

struct LogState {
    QMutex mutex;
    RotatingLogFile file;

    LogState()
#ifdef Q_OS_WIN
        // platformdirs' user_log_dir("fella", appauthor=False) on Windows.
        : file(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Logs/" +
               APP_NAME + ".log") {}
#else
        // platformdirs' user_log_dir("fella", appauthor=False) on Linux: $XDG_STATE_HOME/fella/log/.
        : file(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/" +
               APP_NAME + "/log/" + APP_NAME + ".log") {}
#endif
};

LogState* state = nullptr;

void messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    const char* level = "INFO";
    switch (type) {
        case QtDebugMsg:
            level = "DEBUG";
            break;
        case QtInfoMsg:
            level = "INFO";
            break;
        case QtWarningMsg:
            level = "WARNING";
            break;
        case QtCriticalMsg:
            level = "CRITICAL";
            break;
        case QtFatalMsg:
            level = "FATAL";
            break;
    }
    const QString category = context.category ? QString::fromLatin1(context.category) : QString();
    const QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    const QByteArray line =
        QString("%1 %2 %3: %4\n").arg(timestamp, level, category, message).toUtf8();

    if (state != nullptr) {
        QMutexLocker locker(&state->mutex);
        std::fwrite(line.constData(), 1, line.size(), stderr);
        std::fflush(stderr);
        state->file.write(line);
    } else {
        std::fwrite(line.constData(), 1, line.size(), stderr);
        std::fflush(stderr);
    }
    if (type == QtFatalMsg) {
        std::abort();
    }
}

}  // namespace

void setupLogging() {
    qInstallMessageHandler(messageHandler);
    try {
        state = new LogState();
    } catch (const std::exception& exc) {
        qWarning() << "Could not open log file:" << exc.what();
    }
    qInfo() << "fella starting";
}

}  // namespace fella
