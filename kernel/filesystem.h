// ============================================================================
// Dulciana OS - File System
// The disk of the simulated machine is the folder ~/DulcianaDisk. Apps may
// read files from anywhere, but only create, change or delete them in there,
// so a mistake in the simulator can never touch your own files.
// ============================================================================
#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <QString>

class FileSystem {
public:
    explicit FileSystem(const QString& root = QString());   // default: ~/DulcianaDisk

    bool mount();                                  // create the folder if needed
    QString getRoot() const { return root; }
    bool contains(const QString& path) const;      // is it inside the disk folder?
    QString newFileName(const QString& prefix, const QString& extension) const;  // unused name

private:
    QString root;
};

#endif // FILESYSTEM_H
