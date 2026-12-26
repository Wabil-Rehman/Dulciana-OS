// ============================================================================
// Dulciana OS - Host Process
// The real Linux process behind a simulated one.
//
//   Dulciana OS          Linux
//   ------------------   ------------------------------------------
//   process created      fork() + execv("dulciana-worker")
//   READY / WAITING      kill(SIGSTOP), `ps` shows state T
//   RUNNING              kill(SIGCONT), the worker's heartbeat goes on
//   file job             the worker does the copying, moving, ...
//   TERMINATED           kill(SIGKILL) + waitpid()
//
// Both sides talk through a block of shared memory (mmap).
// ============================================================================
#ifndef HOST_PROCESS_H
#define HOST_PROCESS_H

#include "file_job.h"
#include <atomic>
#include <string>
#include <sys/types.h>

struct SharedBlock {
    std::atomic<unsigned> heartbeat{0};  // counts up while Linux lets the worker run
    std::atomic<int> startJob{0};        // the kernel sets it when the disk is free
    std::atomic<int> progress{0};        // 0..100
    std::atomic<int> result{0};          // 0 = not finished, 1 = ok, -1 = failed
    char message[400] = {0};
};

class HostProcess {
public:
    HostProcess() = default;
    ~HostProcess();
    HostProcess(const HostProcess&) = delete;
    HostProcess& operator=(const HostProcess&) = delete;

    // Full path of dulciana-worker, or "" if it is missing
    static std::string findWorker();

    // fork() + exec(). With a job, the worker waits for startJob() to begin it.
    bool start(const std::string& worker, const std::string& name, const FileJob* job = nullptr);

    void pause();     // SIGSTOP
    void resume();    // SIGCONT
    void kill();      // SIGKILL + waitpid
    bool hasDied();   // killed from outside, for example with `kill` in a terminal

    pid_t getLinuxPid() const { return linuxPid; }
    bool wasEverAlive() const { return shared && shared->heartbeat > 0; }
    bool madeProgress();   // did the worker run since the last call?

    void startJob();
    int getJobProgress() const { return shared ? shared->progress.load() : 0; }
    int getJobResult() const { return shared ? shared->result.load() : 0; }
    std::string getJobMessage() const { return shared ? shared->message : ""; }

private:
    pid_t linuxPid = -1;
    bool paused = false;
    SharedBlock* shared = nullptr;
    unsigned lastHeartbeat = 0;
};

#endif // HOST_PROCESS_H
