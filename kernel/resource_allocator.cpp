// ============================================================================
// Dulciana OS - Resource Allocator Implementation
// ============================================================================
#include "resource_allocator.h"
#include <algorithm>

ResourceAllocator::ResourceAllocator(int cpuCores, QObject* parent)
    : QObject(parent), cores(cpuCores)
{
}

// ---- CPU cores -------------------------------------------------------------

int ResourceAllocator::getFreeCoreCount() const {
    return (int)std::count_if(cores.begin(), cores.end(), [](const CpuCore& c) { return c.pid == -1; });
}

int ResourceAllocator::getCoreOf(int pid) const {
    for (int i = 0; i < (int)cores.size(); i++) {
        if (cores[i].pid == pid) return i;
    }
    return -1;
}

int ResourceAllocator::assignCore(int pid) {
    // Prefer the core this process used last: no context switch needed there
    int chosen = -1;
    for (int i = 0; i < (int)cores.size(); i++) {
        if (cores[i].pid != -1) continue;
        if (chosen == -1 || cores[i].lastPid == pid) chosen = i;
    }
    if (chosen == -1) return -1;
    cores[chosen].pid = pid;
    emit coreAssigned(pid, chosen);
    emit traceMessage(QString("Core %1 assigned to PID=%2").arg(chosen).arg(pid));
    return chosen;
}

void ResourceAllocator::releaseCore(int pid) {
    int core = getCoreOf(pid);
    if (core == -1) return;
    cores[core].pid = -1;
    cores[core].lastPid = pid;
    emit coreReleased(pid, core);
    emit traceMessage(QString("Core %1 released by PID=%2").arg(core).arg(pid));
}

// ---- I/O devices -----------------------------------------------------------

int ResourceAllocator::addIODevice(const std::string& name) {
    int id = nextDeviceId++;
    IODevice d;
    d.id = id;
    d.name = name;
    ioDevices[id] = d;
    return id;
}

bool ResourceAllocator::requestIO(int deviceId, int pid, int ticks) {
    auto it = ioDevices.find(deviceId);
    if (it == ioDevices.end()) return false;
    IODevice& d = it->second;
    d.waitQueue.push_back({pid, ticks});
    if (d.busy) {
        emit traceMessage(QString("PID=%1 queued for %2 behind PID=%3")
            .arg(pid).arg(QString::fromStdString(d.name)).arg(d.currentPid));
        return false;
    }
    startNext(d);
    return true;
}

void ResourceAllocator::startNext(IODevice& d) {
    if (d.waitQueue.empty()) {
        d.busy = false;
        d.currentPid = -1;
        d.ticksLeft = 0;
        return;
    }
    IODevice::Request next = d.waitQueue.front();
    d.waitQueue.pop_front();
    d.busy = true;
    d.currentPid = next.pid;
    d.ticksLeft = next.ticks;
    emit ioStarted(next.pid, d.id);
    emit traceMessage(QString("%1 started work for PID=%2").arg(QString::fromStdString(d.name)).arg(next.pid));
}

void ResourceAllocator::completeIO(int deviceId) {
    auto it = ioDevices.find(deviceId);
    if (it == ioDevices.end() || !it->second.busy) return;
    int finished = it->second.currentPid;
    startNext(it->second);
    emit ioCompleted(finished, deviceId);
}

void ResourceAllocator::cancelIO(int pid) {
    for (auto& [id, d] : ioDevices) {
        d.waitQueue.erase(std::remove_if(d.waitQueue.begin(), d.waitQueue.end(),
            [pid](const IODevice::Request& r) { return r.pid == pid; }), d.waitQueue.end());
        if (d.busy && d.currentPid == pid) startNext(d);
    }
}

void ResourceAllocator::tickDevices() {
    for (auto& [id, d] : ioDevices) {
        if (d.busy && d.ticksLeft > 0) d.ticksLeft--;
    }
}

std::vector<IODevice> ResourceAllocator::getDevices() const {
    std::vector<IODevice> r;
    for (const auto& [id, d] : ioDevices) r.push_back(d);
    return r;
}

std::string ResourceAllocator::getDeviceName(int deviceId) const {
    auto it = ioDevices.find(deviceId);
    return (it != ioDevices.end()) ? it->second.name : "device " + std::to_string(deviceId);
}
