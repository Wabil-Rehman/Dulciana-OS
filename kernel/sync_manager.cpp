// ============================================================================
// Dulciana OS - Synchronization Manager Implementation
// ============================================================================
#include "sync_manager.h"
#include <algorithm>

SyncManager::SyncManager(QObject* parent) : QObject(parent) {}

// ---- Mutexes ---------------------------------------------------------------

int SyncManager::createMutex(const std::string& name) {
    int id;
    {
        std::lock_guard<std::mutex> lock(mtx);
        id = nextMutexId++;
        MutexLock m;
        m.id = id;
        m.name = name;
        mutexes[id] = m;
    }
    emit logMessage(QString("Created mutex '%1' ID=%2").arg(QString::fromStdString(name)).arg(id));
    return id;
}

bool SyncManager::lockMutex(int mutexId, int pid) {
    QString name;
    int owner = -1;
    {
        std::lock_guard<std::mutex> lock(mtx);
        auto it = mutexes.find(mutexId);
        if (it == mutexes.end()) return true;   // nothing to wait for
        MutexLock& m = it->second;
        name = QString::fromStdString(m.name);
        if (!m.locked) {
            m.locked = true;
            m.ownerPid = pid;
        } else {
            owner = m.ownerPid;
            m.waitQueue.push_back(pid);
        }
    }
    if (owner < 0) {
        emit logMessage(QString("PID=%1 locked '%2'").arg(pid).arg(name));
        return true;
    }
    emit logMessage(QString("PID=%1 must wait for '%2', held by PID=%3").arg(pid).arg(name).arg(owner));
    return false;
}

bool SyncManager::unlockMutex(int mutexId, int pid) {
    QString name;
    int next = -1;
    {
        std::lock_guard<std::mutex> lock(mtx);
        auto it = mutexes.find(mutexId);
        if (it == mutexes.end() || it->second.ownerPid != pid) return false;
        MutexLock& m = it->second;
        name = QString::fromStdString(m.name);
        if (m.waitQueue.empty()) {
            m.locked = false;
            m.ownerPid = -1;
        } else {
            next = m.waitQueue.front();
            m.waitQueue.pop_front();
            m.ownerPid = next;      // stays locked, new owner
        }
    }
    emit logMessage(QString("PID=%1 unlocked '%2'").arg(pid).arg(name));
    if (next >= 0) {
        emit logMessage(QString("PID=%1 locked '%2'").arg(next).arg(name));
        emit processUnblocked(next, name);
    }
    return true;
}

// ---- Semaphores ------------------------------------------------------------

int SyncManager::createSemaphore(const std::string& name, int initialValue) {
    int id;
    {
        std::lock_guard<std::mutex> lock(mtx);
        id = nextSemId++;
        Semaphore s;
        s.id = id;
        s.name = name;
        s.value = s.maxValue = initialValue;
        semaphores[id] = s;
    }
    emit logMessage(QString("Created semaphore '%1' ID=%2, value %3")
        .arg(QString::fromStdString(name)).arg(id).arg(initialValue));
    return id;
}

bool SyncManager::semWait(int semId, int pid) {
    QString name;
    int left;
    bool acquired = false;
    {
        std::lock_guard<std::mutex> lock(mtx);
        auto it = semaphores.find(semId);
        if (it == semaphores.end()) return true;
        Semaphore& s = it->second;
        name = QString::fromStdString(s.name);
        if (s.value > 0) {
            s.value--;
            s.holders[pid]++;
            acquired = true;
        } else {
            s.waitQueue.push_back(pid);
        }
        left = s.value;
    }
    emit logMessage(acquired
        ? QString("PID=%1 wait('%2') -> value %3").arg(pid).arg(name).arg(left)
        : QString("PID=%1 must wait for '%2', value 0").arg(pid).arg(name));
    return acquired;
}

bool SyncManager::semSignal(int semId, int pid) {
    QString name;
    int next = -1, value;
    {
        std::lock_guard<std::mutex> lock(mtx);
        auto it = semaphores.find(semId);
        if (it == semaphores.end()) return false;
        Semaphore& s = it->second;
        auto held = s.holders.find(pid);
        if (held == s.holders.end()) return false;   // it never got a unit
        if (--held->second == 0) s.holders.erase(held);
        name = QString::fromStdString(s.name);
        if (s.waitQueue.empty()) {
            s.value++;
        } else {
            next = s.waitQueue.front();   // the unit goes straight to the next waiter
            s.waitQueue.pop_front();
            s.holders[next]++;
        }
        value = s.value;
    }
    emit logMessage(QString("PID=%1 signal('%2') -> value %3").arg(pid).arg(name).arg(value));
    if (next >= 0) emit processUnblocked(next, name);
    return true;
}

// ---- Cleaning up after a dead process --------------------------------------

void SyncManager::releaseAll(int pid) {
    std::vector<int> heldMutexes, heldUnits;
    {
        std::lock_guard<std::mutex> lock(mtx);
        auto forget = [pid](std::deque<int>& q) { q.erase(std::remove(q.begin(), q.end(), pid), q.end()); };
        for (auto& [id, m] : mutexes) {
            forget(m.waitQueue);
            if (m.ownerPid == pid) heldMutexes.push_back(id);
        }
        for (auto& [id, s] : semaphores) {
            forget(s.waitQueue);
            auto held = s.holders.find(pid);
            if (held != s.holders.end()) heldUnits.insert(heldUnits.end(), held->second, id);
        }
    }
    for (int id : heldMutexes) unlockMutex(id, pid);
    for (int id : heldUnits) semSignal(id, pid);
}

// ---- Queries ---------------------------------------------------------------

std::vector<MutexLock> SyncManager::getAllMutexes() const {
    std::lock_guard<std::mutex> lock(mtx);
    std::vector<MutexLock> r;
    for (const auto& [id, m] : mutexes) r.push_back(m);
    return r;
}

std::vector<Semaphore> SyncManager::getAllSemaphores() const {
    std::lock_guard<std::mutex> lock(mtx);
    std::vector<Semaphore> r;
    for (const auto& [id, s] : semaphores) r.push_back(s);
    return r;
}

std::string SyncManager::getMutexName(int id) const {
    std::lock_guard<std::mutex> lock(mtx);
    auto it = mutexes.find(id);
    return (it != mutexes.end()) ? it->second.name : "mutex " + std::to_string(id);
}

std::string SyncManager::getSemaphoreName(int id) const {
    std::lock_guard<std::mutex> lock(mtx);
    auto it = semaphores.find(id);
    return (it != semaphores.end()) ? it->second.name : "semaphore " + std::to_string(id);
}

int SyncManager::getMutexOwner(int id) const {
    std::lock_guard<std::mutex> lock(mtx);
    auto it = mutexes.find(id);
    return (it != mutexes.end()) ? it->second.ownerPid : -1;
}

std::map<int, int> SyncManager::getResourceHolders() const {
    std::lock_guard<std::mutex> lock(mtx);
    std::map<int, int> h;
    for (const auto& [id, m] : mutexes) {
        if (m.locked) h[id] = m.ownerPid;
    }
    return h;
}

std::map<int, int> SyncManager::getResourceWaiters() const {
    std::lock_guard<std::mutex> lock(mtx);
    std::map<int, int> w;
    for (const auto& [id, m] : mutexes) {
        for (int pid : m.waitQueue) w[pid] = id;
    }
    return w;
}
