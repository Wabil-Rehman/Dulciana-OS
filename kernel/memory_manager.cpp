// ============================================================================
// Dulciana OS - Memory Manager Implementation
// Fixed partition allocation with OOM rejection
// ============================================================================
#include "memory_manager.h"
#include <algorithm>

MemoryManager::MemoryManager(int totalMemory, int partitionSize, QObject* parent)
    : QObject(parent), totalMemory(totalMemory), partitionSize(partitionSize)
{
    // Create fixed partitions
    int numPartitions = totalMemory / partitionSize;
    for (int i = 0; i < numPartitions; i++) {
        int base = i * partitionSize;
        partitions.push_back({base, base + partitionSize - 1, partitionSize, 0, false, -1});
    }
}

int MemoryManager::findFreeRun(int partitionsNeeded) const {
    int consecutive = 0;
    for (int i = 0; i < (int)partitions.size(); i++) {
        consecutive = partitions[i].allocated ? 0 : consecutive + 1;
        if (consecutive >= partitionsNeeded) return i - partitionsNeeded + 1;
    }
    return -1;
}

bool MemoryManager::allocate(int pid, int requiredSize) {
    // First fit: the first run of free partitions that is long enough
    int needed = std::max(1, (requiredSize + partitionSize - 1) / partitionSize);
    int start;
    {
        std::lock_guard<std::mutex> lock(mtx);
        start = findFreeRun(needed);
        int left = requiredSize;
        for (int i = start; start >= 0 && i < start + needed; i++) {
            partitions[i].allocated = true;
            partitions[i].ownerPid = pid;
            partitions[i].used = std::min(left, partitionSize);
            left -= partitions[i].used;
        }
    }
    if (start < 0) {
        emit outOfMemory(pid, requiredSize);
        emit logMessage(QString("OOM: cannot allocate %1KB for PID=%2. Rejected!")
            .arg(requiredSize).arg(pid));
        return false;
    }
    int size = needed * partitionSize;
    emit memoryAllocated(pid, start * partitionSize, size);
    emit logMessage(QString("Allocated %1KB at base=%2 for PID=%3 (%4 partitions, %5KB wasted)")
        .arg(size).arg(start * partitionSize).arg(pid).arg(needed).arg(size - requiredSize));
    return true;
}

void MemoryManager::deallocate(int pid) {
    int freed = 0;
    {
        std::lock_guard<std::mutex> lock(mtx);
        for (auto& p : partitions) {
            if (p.ownerPid != pid) continue;
            p.allocated = false;
            p.ownerPid = -1;
            p.used = 0;
            freed += p.size;
        }
    }
    if (freed > 0) {
        emit memoryDeallocated(pid, freed);
        emit logMessage(QString("Freed %1KB from PID=%2").arg(freed).arg(pid));
    }
}

int MemoryManager::getUsedMemory() const {
    std::lock_guard<std::mutex> lock(mtx);
    int used = 0;
    for (const auto& p : partitions) {
        if (p.allocated) used += p.size;
    }
    return used;
}

int MemoryManager::getWastedMemory() const {
    std::lock_guard<std::mutex> lock(mtx);
    int wasted = 0;
    for (const auto& p : partitions) {
        if (p.allocated) wasted += p.size - p.used;
    }
    return wasted;
}

int MemoryManager::getLargestFreeBlock() const {
    std::lock_guard<std::mutex> lock(mtx);
    int run = 0, longest = 0;
    for (const auto& p : partitions) {
        run = p.allocated ? 0 : run + 1;
        longest = std::max(longest, run);
    }
    return longest * partitionSize;
}

int MemoryManager::getFreePartitionCount() const {
    std::lock_guard<std::mutex> lock(mtx);
    return (int)std::count_if(partitions.begin(), partitions.end(),
        [](const MemoryPartition& p) { return !p.allocated; });
}

std::vector<MemoryPartition> MemoryManager::getPartitions() const {
    std::lock_guard<std::mutex> lock(mtx);
    return partitions;
}

int MemoryManager::getProcessBase(int pid) const {
    std::lock_guard<std::mutex> lock(mtx);
    for (const auto& p : partitions) {
        if (p.ownerPid == pid) return p.base;
    }
    return -1;
}

int MemoryManager::getProcessLimit(int pid) const {
    std::lock_guard<std::mutex> lock(mtx);
    int limit = -1;
    for (const auto& p : partitions) {
        if (p.ownerPid == pid) limit = p.limit;
    }
    return limit;
}
