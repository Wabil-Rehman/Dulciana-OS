// ============================================================================
// Dulciana OS - System Logger
// ============================================================================
#ifndef SYSTEM_LOGGER_H
#define SYSTEM_LOGGER_H

#include <deque>
#include <mutex>
#include <vector>
#include <QDateTime>
#include <QObject>
#include <QString>

struct LogEntry {
    QDateTime timestamp;
    QString level;    // INFO, WARN, ERROR, DEBUG
    QString source;   // Which subsystem
    QString message;

    QString formatted() const;
};

class SystemLogger : public QObject {
    Q_OBJECT
public:
    explicit SystemLogger(QObject* parent = nullptr);
    ~SystemLogger() override = default;

    void log(const QString& level, const QString& source, const QString& message);
    void info(const QString& source, const QString& message) { log("INFO", source, message); }
    void warn(const QString& source, const QString& message) { log("WARN", source, message); }
    void error(const QString& source, const QString& message) { log("ERROR", source, message); }
    void debug(const QString& source, const QString& message) { log("DEBUG", source, message); }

    std::vector<LogEntry> getAllLogs() const;
    void clearLogs();

signals:
    void newLogEntry(const LogEntry& entry);

private:
    static constexpr size_t MAX_LOGS = 1000;
    std::deque<LogEntry> logs;   // INFO and above
    mutable std::mutex mtx;      // never held while a signal is emitted
};

#endif // SYSTEM_LOGGER_H
