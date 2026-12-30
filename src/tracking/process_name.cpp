#include "process_name.h"

#ifdef Q_OS_WIN
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#else
#include <QFile>
#include <QTextStream>
#endif

namespace fella {

QString processNameForPid(std::int64_t pid) {
    if (pid <= 0) {
        return {};
    }
#ifdef Q_OS_WIN
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
                                static_cast<DWORD>(pid));
    if (handle != nullptr) {
        wchar_t buffer[MAX_PATH + 1] = {};
        DWORD size = MAX_PATH + 1;
        if (QueryFullProcessImageNameW(handle, 0, buffer, &size) && size > 0) {
            CloseHandle(handle);
            const QString full = QString::fromWCharArray(buffer, static_cast<int>(size));
            return full.mid(full.lastIndexOf('\\') + 1);
        }
        wchar_t moduleName[MAX_PATH + 1] = {};
        const DWORD copied = GetModuleBaseNameW(handle, nullptr, moduleName, MAX_PATH + 1);
        CloseHandle(handle);
        if (copied > 0) {
            return QString::fromWCharArray(moduleName, static_cast<int>(copied));
        }
    }
    return {};
#else
    const QString commPath = QString("/proc/%1/comm").arg(pid);
    QFile comm(commPath);
    if (comm.open(QIODevice::ReadOnly)) {
        const QString name = QString::fromUtf8(comm.readAll()).trimmed();
        if (!name.isEmpty()) {
            return name;
        }
    }
    // Fallback for kernels/containers with an unreadable or empty comm file.
    QFile cmdline(QString("/proc/%1/cmdline").arg(pid));
    if (cmdline.open(QIODevice::ReadOnly)) {
        const QByteArray data = cmdline.readAll();
        const QByteArray arg = data.left(data.indexOf('\0'));
        if (!arg.isEmpty()) {
            const QString full = QString::fromLocal8Bit(arg);
            return full.mid(full.lastIndexOf('/') + 1);
        }
    }
    return {};
#endif
}

}  // namespace fella
