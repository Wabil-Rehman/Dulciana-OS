// ============================================================================
// Dulciana OS - System Logger Implementation
// ============================================================================
#include "system_logger.h"

SystemLogger::SystemLogger(QObject* parent) : QObject(parent) {}

QString LogEntry::formatted() const {
    return QString("[%1] [%2] [%3] %4")
        .arg(timestamp.toString("hh:mm:ss.zzz"), level, source, message);
}

void SystemLogger::log(const QString& level, const QString& source, const QString& message) {
    LogEntry entry{QDateTime::currentDateTime(), level, source, message};
    // Scheduling detail (DEBUG) would push everything else out of the history,
    // so it only goes to whoever is listening right now.
    if (level != "DEBUG") {
        std::lock_guard<std::mutex> lock(mtx);
        logs.push_back(entry);
        if (logs.size() > MAX_LOGS) logs.pop_front();
    }
    emit newLogEntry(entry);
}

std::vector<LogEntry> SystemLogger::getAllLogs() const {
    std::lock_guard<std::mutex> lock(mtx);
    return std::vector<LogEntry>(logs.begin(), logs.end());
}

void SystemLogger::clearLogs() {
    std::lock_guard<std::mutex> lock(mtx);
    logs.clear();
}
