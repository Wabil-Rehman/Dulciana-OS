// ============================================================================
// Dulciana OS - Interrupt Handler Implementation
// ============================================================================
#include "interrupt_handler.h"

InterruptHandler::InterruptHandler(QObject* parent) : QObject(parent) {}

QString InterruptHandler::typeName(InterruptType type) {
    switch (type) {
        case InterruptType::TIMER:        return "TIMER";
        case InterruptType::IO_COMPLETE:  return "IO_COMPLETE";
        case InterruptType::PROCESS_EXIT: return "PROCESS_EXIT";
        case InterruptType::KILL_PROCESS: return "KILL_PROCESS";
        case InterruptType::MINIMIZE:     return "MINIMIZE";
        case InterruptType::RESTORE:      return "RESTORE";
        case InterruptType::SYSTEM_CALL:  return "SYSTEM_CALL";
    }
    return "UNKNOWN";
}

void InterruptHandler::raiseInterrupt(InterruptType type, int pid, const std::string& data) {
    QString text = QString("%1 for PID=%2").arg(typeName(type)).arg(pid);
    if (!data.empty()) text += ": " + QString::fromStdString(data);

    // These three arrive many times per second, so they are logged as detail
    bool routine = type == InterruptType::TIMER || type == InterruptType::IO_COMPLETE
                || type == InterruptType::SYSTEM_CALL;
    if (routine) emit traceMessage(text); else emit logMessage(text);

    emit interruptRaised(static_cast<int>(type), pid, QString::fromStdString(data));
    auto it = handlers.find(type);
    if (it != handlers.end()) it->second(pid, data);
}

void InterruptHandler::registerHandler(InterruptType type, Handler handler) {
    handlers[type] = std::move(handler);
}
