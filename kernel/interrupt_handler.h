// ============================================================================
// Dulciana OS - Interrupt Handler
// ============================================================================
#ifndef INTERRUPT_HANDLER_H
#define INTERRUPT_HANDLER_H

#include <functional>
#include <map>
#include <string>
#include <QObject>

enum class InterruptType {
    TIMER,          // the quantum of a running process is over
    IO_COMPLETE,    // a device, a timer or the user has something for a waiting process
    PROCESS_EXIT,   // a process ended by itself or its window was closed
    KILL_PROCESS,   // Task Manager or the deadlock detector ends a process
    MINIMIZE,       // window hidden: the process moves to the background queue
    RESTORE,        // window shown again: back to its own queue
    SYSTEM_CALL     // software interrupt: a process asks the kernel for something
};

class InterruptHandler : public QObject {
    Q_OBJECT
public:
    using Handler = std::function<void(int pid, const std::string& data)>;

    explicit InterruptHandler(QObject* parent = nullptr);
    ~InterruptHandler() override = default;

    void raiseInterrupt(InterruptType type, int pid, const std::string& data = "");
    void registerHandler(InterruptType type, Handler handler);
    int getHandlerCount() const { return (int)handlers.size(); }
    static QString typeName(InterruptType type);

signals:
    void interruptRaised(int type, int pid, const QString& data);
    void logMessage(const QString& msg);
    void traceMessage(const QString& msg);

private:
    std::map<InterruptType, Handler> handlers;
};

#endif // INTERRUPT_HANDLER_H
