// ============================================================================
// Dulciana OS - Synchronization Manager
// Mutex and Semaphore implementation for shared resource access.
//
// lockMutex() and semWait() return false when the caller has to wait. The
// kernel then blocks that process. When the resource is handed over later,
// processUnblocked() tells the kernel to wake it up.
// ============================================================================
#ifndef SYNC_MANAGER_H
#define SYNC_MANAGER_H

#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include <QObject>

struct MutexLock {
    int id = 0;
    std::string name;
    int ownerPid = -1;  // -1 if free
    bool locked = false;
    std::deque<int> waitQueue;  // PIDs waiting for this mutex
};

struct Semaphore {
    int id = 0;
    std::string name;
    int value = 0;
    int maxValue = 0;
    std::map<int, int> holders;  // PID -> units it holds
    std::deque<int> waitQueue;
};

class SyncManager : public QObject {
    Q_OBJECT
public:
    explicit SyncManager(QObject* parent = nullptr);
    ~SyncManager() override = default;

    // Mutex operations
    int createMutex(const std::string& name);
    bool lockMutex(int mutexId, int pid);     // false: the caller must wait
    bool unlockMutex(int mutexId, int pid);   // hands the lock to the next waiter

    // Semaphore operations
    int createSemaphore(const std::string& name, int initialValue);
    bool semWait(int semId, int pid);         // P operation, false: must wait
    bool semSignal(int semId, int pid);       // V operation

    // A process died: free everything it held and forget that it was waiting
    void releaseAll(int pid);

    // Query
    std::vector<MutexLock> getAllMutexes() const;
    std::vector<Semaphore> getAllSemaphores() const;
    std::string getMutexName(int id) const;
    std::string getSemaphoreName(int id) const;
    int getMutexOwner(int id) const;

    // For deadlock detection
    std::map<int, int> getResourceHolders() const;   // resource -> pid
    std::map<int, int> getResourceWaiters() const;   // pid -> resource

signals:
    void processUnblocked(int pid, const QString& resource);
    void logMessage(const QString& msg);

private:
    std::map<int, MutexLock> mutexes;
    std::map<int, Semaphore> semaphores;
    int nextMutexId = 1;
    int nextSemId = 1;
    mutable std::mutex mtx;   // never held while a signal is emitted
};

#endif // SYNC_MANAGER_H
