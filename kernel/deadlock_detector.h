// ============================================================================
// Dulciana OS - Deadlock Detector
// Resource Allocation Graph (RAG) with cycle detection
//
// Only mutexes go into the graph. A mutex has one instance, so a cycle always
// means deadlock. For a semaphore with several units a cycle would not prove it.
// ============================================================================
#ifndef DEADLOCK_DETECTOR_H
#define DEADLOCK_DETECTOR_H

#include <map>
#include <set>
#include <vector>
#include <QObject>

class DeadlockDetector : public QObject {
    Q_OBJECT
public:
    explicit DeadlockDetector(QObject* parent = nullptr);
    ~DeadlockDetector() override = default;

    // Build RAG from current state
    void buildRAG(const std::map<int, int>& holders, const std::map<int, int>& waiters);

    // Detect cycles in RAG
    bool detectCycle();

    // The processes on the cycle, each listed once
    std::vector<int> getDeadlockedProcesses() const { return deadlockedPids; }

    // Resolution: suggest which process to kill (the youngest one on the cycle)
    int suggestVictim() const;

    // Edges "PID waits for PID"
    std::map<int, std::set<int>> getRAG() const { return adjList; }

signals:
    void deadlockDetected(const std::vector<int>& pids);
    void logMessage(const QString& msg);

private:
    bool dfs(int node, std::set<int>& visited, std::vector<int>& path);

    std::map<int, std::set<int>> adjList;  // adjacency list for RAG
    std::vector<int> deadlockedPids;
};

#endif // DEADLOCK_DETECTOR_H
