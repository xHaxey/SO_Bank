#pragma once
#include "Error.h"
#include <cerrno>

enum class IPCStatus
{
    OK,             // Wszystko dobrze
    INTERRUPTED,    // errno == EINTR
    WOULDBLOCK,     // errno == EAGAIN / ENOMSG przy IPC_NOWAIT
    REMOVED,        // errno == EIDRM / EINVAL (zasób usunięty przy zamykaniu)
    ERROR           // realny błąd
};

inline void ReportIPCError(IErrorReporter* reporter, const char* msg, const char* type, int errCode, int severity = 2)
{
    ErrorData data = MakeError(msg, type, severity, errCode);
    if (reporter != nullptr)
    {
        reporter->Send(data);
    }
    else
    {
        FallbackError(data);
    }
}

inline IPCStatus ErrnoToStatus(int errCode)
{
    switch(errCode)
    {
        case EINTR:
        {
            return IPCStatus::INTERRUPTED;
        }
        case EAGAIN:
        case ENOMSG:
        {
            return IPCStatus::WOULDBLOCK;
        }
        case EIDRM:
        case EINVAL:
        {
            return IPCStatus::REMOVED;
        }
        default:
        {
            return IPCStatus::ERROR;
        }
    }
}