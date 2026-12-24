#pragma once
#include "SemaphoreSet.h"
#include "Error.h"
#include "BankIPC.h"
#include <string>

enum class LogRole 
{
    DYREKTOR,
    BILETOMAT,
    KASJER,
    DKI,
    DKB,
    DKZ,
    EKH,
    KLIENT,
    VIP,
    SIGNAL,
    SYSTEM
};

class Logger
{
public:
    Logger(SemaphoreSet& sems, const BankState* state, IErrorReporter* reporter);
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    ~Logger();

    void Log(LogRole role, const std::string& message);

    void LogDailyReport(pid_t clientPid, StationType targetStation, const char* issuedBy, const char* reason);

    bool IsValid() const;

    static bool ResetFiles(IErrorReporter* reporter);

private:
    std::string RoleToColor(LogRole role);

    std::string RoleToString(LogRole role);

    static bool WriteAll(int fd, const char* data, size_t len, IErrorReporter* reporter);
    
    std::string FormatTimeStamp() const;

private:
    SemaphoreSet& m_sems;
    const BankState* m_state = nullptr;

    IErrorReporter* m_reporter = nullptr;

    int m_logFd = -1;
    int m_reportFd = -1;

    bool m_useColor = false;
};