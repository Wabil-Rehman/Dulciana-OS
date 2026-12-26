// ============================================================================
// Dulciana OS - Worker
// The program that every simulated process execs. Started as
//   dulciana-worker <name> <shared memory fd> [verb source target]
// It lives in a loop until the kernel (or `kill` in a terminal) ends it.
// ============================================================================
#include "host_process.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <iostream>
#include <sys/mman.h>
#include <unistd.h>

static const double DISK_SECONDS = 1.5;   // how long the simulated disk takes

static FileJobResult doJob(char** argv, SharedBlock* shared) {
    FileJob job{argv[3], argv[4], argv[5], ""};
    if (job.verb == "create")
        job.content.assign(std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>());
    return runFileJob(job, DISK_SECONDS, [shared](int percent) {
        shared->progress = percent;
        shared->heartbeat++;
    });
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "dulciana-worker is started by DulcianaOS, not by hand.\n");
        return 2;
    }
    int fd = std::atoi(argv[2]);
    void* map = mmap(nullptr, sizeof(SharedBlock), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) return 1;
    close(fd);
    auto* shared = static_cast<SharedBlock*>(map);
    const bool hasJob = argc >= 6;

    while (true) {
        shared->heartbeat++;
        if (hasJob && shared->startJob && shared->result == 0) {
            FileJobResult r = doJob(argv, shared);
            std::strncpy(shared->message, r.message.c_str(), sizeof(shared->message) - 1);
            shared->result = r.ok ? 1 : -1;
        }
        usleep(10000);   // 10 ms: sign of life without using real CPU time
    }
}
