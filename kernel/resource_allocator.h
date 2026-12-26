// ============================================================================
// Dulciana OS - Resource Allocator
// CPU allocation, I/O device queuing
// ============================================================================
#ifndef RESOURCE_ALLOCATOR_H
#define RESOURCE_ALLOCATOR_H

#include "pcb.h"
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <QObject>

struct CpuCore {
    int pid = -1;             // -1 if idle
    int lastPid = -1;         // who used it before; a different one = context switch
    CPURegisters registers;   // live registers of the running process
};

struct IODevice {
    int id = 0;
    std::string name;
    bool busy = false;
    int currentPid = -1;      // -1 if free
    int ticksLeft = 0;        // of the current request
    struct Request { int pid; int ticks; };
    std::deque<Request> waitQueue;
};

class ResourceAllocator : public QObject {
    Q_OBJECT
public:
    explicit ResourceAllocator(int cpuCores = 2, QObject* parent = nullptr);
    ~ResourceAllocator() override = default;

    // CPU core management
    int getTotalCores() const { return (int)cores.size(); }
    int getFreeCoreCount() const;
    int assignCore(int pid);          // the core's number, or -1
    void releaseCore(int pid);
    int getCoreOf(int pid) const;     // -1 if it is not on a core
    CpuCore& getCore(int core) { return cores[core]; }
    const std::vector<CpuCore>& getCores() const { return cores; }

    // I/O device management
    int addIODevice(const std::string& name);
    bool requestIO(int deviceId, int pid, int ticks);  // false: queued behind others
    void completeIO(int deviceId);
    void cancelIO(int pid);           // the process died
    std::vector<IODevice> getDevices() const;
    std::string getDeviceName(int deviceId) const;
    void tickDevices();               // one tick of work for every busy device

signals:
    void coreAssigned(int pid, int core);
    void coreReleased(int pid, int core);
    void ioStarted(int pid, int deviceId);
    void ioCompleted(int pid, int deviceId);
    void traceMessage(const QString& msg);

private:
    void startNext(IODevice& device);

    std::vector<CpuCore> cores;
    std::map<int, IODevice> ioDevices;
    int nextDeviceId = 1;
};

#endif // RESOURCE_ALLOCATOR_H
