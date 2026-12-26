// ============================================================================
// Dulciana OS - File System Implementation
// ============================================================================
#include "filesystem.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>

FileSystem::FileSystem(const QString& path)
    : root(path.isEmpty() ? QDir::homePath() + "/DulcianaDisk" : path)
{
}

bool FileSystem::mount() {
    return QDir().mkpath(root) && QFileInfo(root).isWritable();
}

bool FileSystem::contains(const QString& path) const {
    if (path.trimmed().isEmpty()) return false;
    // Resolve ".." and symbolic links in the folder part; the file itself may be new
    QString folder = QFileInfo(QFileInfo(path).absolutePath()).canonicalFilePath();
    QString disk = QFileInfo(root).canonicalFilePath();
    return !disk.isEmpty() && (folder == disk || folder.startsWith(disk + "/"));
}

QString FileSystem::newFileName(const QString& prefix, const QString& extension) const {
    QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss");
    QString name = QString("%1/%2-%3.%4").arg(root, prefix, stamp, extension);
    for (int i = 2; QFileInfo::exists(name); i++)
        name = QString("%1/%2-%3-%4.%5").arg(root, prefix, stamp).arg(i).arg(extension);
    return name;
}
