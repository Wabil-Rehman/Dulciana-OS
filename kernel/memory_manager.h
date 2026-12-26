// ============================================================================
// Dulciana OS - Memory Manager
// Fixed partition allocation, per-process RAM tracking
// ============================================================================
#ifndef MEMORY_MANAGER_H
#define MEMORY_MANAGER_H

#include <vector>
#include <mutex>
#include <QObject>

struct MemoryPartition {
    int base;
    int limit;
    int size;
    int used;      // KB the owner really asked for; size - used is wasted
    bool allocated;
    int ownerPid;  // -1 if free
};

class MemoryManager : public QObject {
    Q_OBJECT
public:
    explicit MemoryManager(int totalMemory = 1024, int partitionSize = 64, QObject* parent = nullptr);
    ~MemoryManager() override = default;

    // Allocate memory for a process
    bool allocate(int pid, int requiredSize);

    // Deallocate memory when process terminates
    void deallocate(int pid);

    // Query
    int getTotalMemory() const { return totalMemory; }
    int getPartitionSize() const { return partitionSize; }
    int getUsedMemory() const;          // KB in allocated partitions
    int getFreeMemory() const { return totalMemory - getUsedMemory(); }
    int getWastedMemory() const;        // internal fragmentation, in KB
    int getLargestFreeBlock() const;    // smaller than free memory = external fragmentation
    int getPartitionCount() const { return (int)partitions.size(); }
    int getFreePartitionCount() const;
    std::vector<MemoryPartition> getPartitions() const;
    bool hasEnoughMemory(int requiredSize) const { return requiredSize <= getLargestFreeBlock(); }

    // Get memory bounds for a process
    int getProcessBase(int pid) const;
    int getProcessLimit(int pid) const;

signals:
    void memoryAllocated(int pid, int base, int size);
    void memoryDeallocated(int pid, int size);
    void outOfMemory(int pid, int requested);
    void logMessage(const QString& msg);

private:
    int findFreeRun(int partitionsNeeded) const;   // index of the first one, or -1

    int totalMemory;
    int partitionSize;
    std::vector<MemoryPartition> partitions;
    mutable std::mutex mtx;   // never held while a signal is emitted
};

#endif // MEMORY_MANAGER_H
