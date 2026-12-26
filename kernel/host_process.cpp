// ============================================================================
// Dulciana OS - Host Process Implementation (Linux only)
// ============================================================================
#include "host_process.h"
#include <csignal>
#include <fcntl.h>
#include <limits.h>
#include <new>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

HostProcess::~HostProcess() {
    kill();
    if (shared) munmap(shared, sizeof(SharedBlock));
}

std::string HostProcess::findWorker() {
    char path[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (n <= 0) return "";
    std::string worker(path, (size_t)n);
    worker = worker.substr(0, worker.rfind('/') + 1) + "dulciana-worker";
    return access(worker.c_str(), X_OK) == 0 ? worker : "";
}

bool HostProcess::start(const std::string& worker, const std::string& name, const FileJob* job) {
    // Shared memory without a file name, so nothing is left behind after a crash
    int fd = memfd_create("dulciana-shared", MFD_CLOEXEC);
    if (fd < 0) return false;
    void* map = MAP_FAILED;
    if (ftruncate(fd, sizeof(SharedBlock)) == 0)
        map = mmap(nullptr, sizeof(SharedBlock), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) { close(fd); return false; }
    shared = new (map) SharedBlock();

    // The text of a new file becomes the worker's standard input
    int input = -1;
    if (job && job->verb == "create") {
        input = memfd_create("dulciana-stdin", MFD_CLOEXEC);
        size_t written = 0;
        while (input >= 0 && written < job->content.size()) {
            ssize_t n = write(input, job->content.data() + written, job->content.size() - written);
            if (n <= 0) { close(input); input = -1; break; }
            written += (size_t)n;
        }
        if (input < 0) { close(fd); return false; }
        lseek(input, 0, SEEK_SET);
    }

    // Everything the child needs is prepared before fork(): after it, the child
    // may only make plain system calls until exec() has replaced it.
    std::vector<std::string> args = {"dulciana-worker", name, std::to_string(fd)};
    if (job) args.insert(args.end(), {job->verb, job->source, job->target});
    std::vector<char*> argv;
    for (auto& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    const pid_t simulator = getpid();

    linuxPid = fork();
    if (linuxPid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);        // never outlive the simulator
        if (getppid() != simulator) _exit(1);
        fcntl(fd, F_SETFD, 0);                   // keep the shared memory across exec()
        if (input >= 0) dup2(input, STDIN_FILENO);
        execv(worker.c_str(), argv.data());
        _exit(127);
    }
    close(fd);
    if (input >= 0) close(input);
    if (linuxPid < 0) return false;
    pause();   // created, but the scheduler has not given it the CPU yet
    return true;
}

void HostProcess::pause() {
    if (linuxPid <= 0 || paused) return;
    ::kill(linuxPid, SIGSTOP);
    paused = true;
}

void HostProcess::resume() {
    if (linuxPid <= 0 || !paused) return;
    ::kill(linuxPid, SIGCONT);
    paused = false;
}

void HostProcess::kill() {
    if (linuxPid <= 0) return;
    ::kill(linuxPid, SIGKILL);
    waitpid(linuxPid, nullptr, 0);   // collect it, or it stays behind as a zombie
    linuxPid = -1;
}

bool HostProcess::hasDied() {
    if (linuxPid <= 0) return false;
    int status = 0;
    if (waitpid(linuxPid, &status, WNOHANG) != linuxPid) return false;
    linuxPid = -1;
    return true;
}

bool HostProcess::madeProgress() {
    if (!shared) return false;
    unsigned now = shared->heartbeat;
    bool moved = now != lastHeartbeat;
    lastHeartbeat = now;
    return moved;
}

void HostProcess::startJob() {
    if (shared) shared->startJob = 1;
    resume();
}
