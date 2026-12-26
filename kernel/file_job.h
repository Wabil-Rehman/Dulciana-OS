// ============================================================================
// Dulciana OS - File Jobs
// Create, copy, move and delete. The work runs in a separate Linux process
// (dulciana-worker), so this file uses no Qt.
// ============================================================================
#ifndef FILE_JOB_H
#define FILE_JOB_H

#include <functional>
#include <string>

struct FileJob {
    std::string verb;      // "create", "copy", "move" or "delete"
    std::string source;    // not used by "create"
    std::string target;    // not used by "delete"
    std::string content;   // only used by "create"
};

struct FileJobResult {
    bool ok = false;
    std::string message;
};

// onProgress gets 0..100. The job takes `seconds` at least, like a slow disk,
// so that WAITING and the disk queue can be seen on screen.
FileJobResult runFileJob(const FileJob& job, double seconds,
                         const std::function<void(int)>& onProgress);

#endif // FILE_JOB_H
