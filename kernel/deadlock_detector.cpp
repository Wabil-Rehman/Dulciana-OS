// ============================================================================
// Dulciana OS - Deadlock Detector Implementation
// ============================================================================
#include "deadlock_detector.h"
#include <algorithm>
#include <QStringList>

DeadlockDetector::DeadlockDetector(QObject* parent) : QObject(parent) {}

void DeadlockDetector::buildRAG(const std::map<int, int>& holders, const std::map<int, int>& waiters) {
    adjList.clear();
    deadlockedPids.clear();
    // waiters: pid -> resource, holders: resource -> pid
    // Edge: waiting_pid -> resource -> holding_pid
    for (const auto& [pid, res] : waiters) {
        auto it = holders.find(res);
        if (it != holders.end()) adjList[pid].insert(it->second);
    }
}

bool DeadlockDetector::detectCycle() {
    deadlockedPids.clear();
    std::set<int> visited;
    for (const auto& entry : adjList) {
        std::vector<int> path;
        if (visited.count(entry.first) || !dfs(entry.first, visited, path)) continue;

        QStringList names;
        for (int pid : deadlockedPids) names << QString("PID=%1").arg(pid);
        emit logMessage(QString("DEADLOCK DETECTED: %1 processes wait for each other (%2)")
            .arg(deadlockedPids.size()).arg(names.join(" -> ")));
        emit deadlockDetected(deadlockedPids);
        return true;
    }
    return false;
}

bool DeadlockDetector::dfs(int node, std::set<int>& visited, std::vector<int>& path) {
    visited.insert(node);
    path.push_back(node);
    auto it = adjList.find(node);
    if (it != adjList.end()) {
        for (int neighbor : it->second) {
            // Back to a process on the current path: everything from there on is the cycle
            auto start = std::find(path.begin(), path.end(), neighbor);
            if (start != path.end()) {
                deadlockedPids.assign(start, path.end());
                return true;
            }
            if (!visited.count(neighbor) && dfs(neighbor, visited, path)) return true;
        }
    }
    path.pop_back();
    return false;
}

int DeadlockDetector::suggestVictim() const {
    if (deadlockedPids.empty()) return -1;
    return *std::max_element(deadlockedPids.begin(), deadlockedPids.end());
}
