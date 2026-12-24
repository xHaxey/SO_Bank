#include <fcntl.h>
#include <unistd.h>
#include <cstdio>
#include "Logger.h"

Logger::Logger(SemaphoreSet &sems, const BankState *state, IErrorReporter *reporter) : m_sems(sems), m_state(state), m_reporter(reporter)
{
    if (m_state == nullptr) return;

    m_useColor = (isatty(STDOUT_FILENO) != 0);

    while ((m_logFd = open("bank_symulacja.log", O_WRONLY | O_CREAT | O_APPEND, 0600)) == -1 && errno == EINTR) {}

    if (m_logFd == -1)
    {
        ReportIPCError(m_reporter, "Nie udało się otworzyć pliku \"bank_symulacja.log\"!", "FILE", errno, 3);
        return;
    }
 
    while ((m_reportFd = open("raport_dzienny.txt", O_WRONLY | O_CREAT | O_APPEND, 0600)) == -1 && errno == EINTR) {}

    if (m_reportFd == -1)
    {
        ReportIPCError(m_reporter, "Nie udało się otworzyć pliku \"raport_dzienny.txt\"!", "FILE", errno, 3);
        close(m_logFd);
        m_logFd = -1;
        return;
    }
}

Logger::~Logger()
{
    int result = 0;
    if (m_logFd != -1) 
    {
        result = close(m_logFd);
        if (result == -1)
        {
            ReportIPCError(m_reporter, "Nie udało się zamknąć pliku \"bank_symulacja.log\"!", "FILE", errno, 3);
        }
    }
    if(m_reportFd != -1) 
    {
        result = close(m_reportFd);

        if (result == -1)
        {
            ReportIPCError(m_reporter, "Nie udało się zamknąć pliku \"raport_dzienny.txt\"!", "FILE", errno, 3);
        }
    }
}

void Logger::Log(LogRole role, const std::string &message)
{
    if (!IsValid())
    {
        return;
    }

    std::string prefix = "[" + FormatTimeStamp() + "] [" 
    + std::to_string(getpid()) + "] [" + RoleToString(role) + "] "; 

    std::string plainLine = prefix + message + '\n';
    std::string termLine = RoleToColor(role) + prefix + message + "\033[0m\n";

    SemLockGuard lock(m_sems, SEM_LOG_MUTEX);

    if (!lock.IsLocked())
    {
        return;
    }

    if (m_useColor)
    {
        WriteAll(STDOUT_FILENO, termLine.c_str(), termLine.size(), m_reporter);
    }
    else
    {
        WriteAll(STDOUT_FILENO, plainLine.c_str(), plainLine.size(), m_reporter);
    }

    WriteAll(m_logFd, plainLine.c_str(), plainLine.size(), m_reporter);
}

void Logger::LogDailyReport(pid_t clientPid, StationType targetStation, const char *issuedBy, const char *reason)
{
    if (!IsValid())
    {
        return;
    }

    if (issuedBy == nullptr || reason == nullptr)
    {
        return;
    }

    std::string logLine = "[" + FormatTimeStamp() + "] " + "id: <" 
    + std::to_string(clientPid) + "> - skierowanie do <" + StationName(targetStation) 
    + "> - wystawił <" + issuedBy + "> (" + reason + ")";
 
    {
        SemLockGuard lock(m_sems, SEM_LOG_MUTEX);

        if (!lock.IsLocked())
        {
            return;
        }

        std::string reportLine = logLine + '\n';
        WriteAll(m_reportFd, reportLine.c_str(), reportLine.size(), m_reporter);
    }

    Log(LogRole::SYSTEM, logLine);
}

bool Logger::IsValid() const
{
    return m_logFd != -1 && m_reportFd != -1 && m_state != nullptr;
}

bool Logger::ResetFiles(IErrorReporter *reporter)
{
    int fd = -1;
    while ((fd = open("bank_symulacja.log", O_WRONLY | O_CREAT | O_TRUNC, 0600)) == -1 && errno == EINTR) {}

    if (fd == -1)
    {
        ReportIPCError(reporter, "Nie udało się otworzyć pliku \"bank_symulacja.log\"!", "FILE", errno, 3);
        return false;
    }

    if (!WriteAll(fd, "=== LOG SYMULCJI ===\n", 21, reporter))
    {
        close(fd);
        return false;
    }

    close(fd);

    while ((fd = open("raport_dzienny.txt", O_WRONLY | O_CREAT | O_TRUNC, 0600)) == -1 && errno == EINTR) {}

    if (fd == -1)
    {
        ReportIPCError(reporter, "Nie udało się otworzyć pliku \"raport_dzienny.txt\"!", "FILE", errno, 3);
        return false;
    }

    if (!WriteAll(fd, "=== RAPORT DZIENNY ===\n", 23, reporter))
    {
        close(fd);
        return false;
    }

    close(fd);
    return true;
}

std::string Logger::RoleToColor(LogRole role)
{
    switch (role)
    {
        case LogRole::DYREKTOR:     return "\033[1;38;2;56;189;248m";
        case LogRole::BILETOMAT:    return "\033[38;2;45;212;191m";
        case LogRole::KASJER:       return "\033[38;2;80;220;130m";
        case LogRole::DKI:          return "\033[38;2;96;165;250m";
        case LogRole::DKB:          return "\033[38;2;129;140;248m";
        case LogRole::DKZ:          return "\033[38;2;167;139;250m";
        case LogRole::EKH:          return "\033[38;2;192;132;252m";
        case LogRole::KLIENT:       return "\033[38;2;186;205;230m";
        case LogRole::VIP:          return "\033[1;38;2;232;121;249m";
        case LogRole::SIGNAL:       return "\033[1;38;2;255;95;64m";
        case LogRole::SYSTEM:       return "\033[38;2;148;226;213m";
    }
    return "\033[0m";
}

std::string Logger::RoleToString(LogRole role)
{
    switch (role)
    {
        case LogRole::DYREKTOR:     return "DYREKTOR ";
        case LogRole::BILETOMAT:    return "BILETOMAT";
        case LogRole::KASJER:       return "KASJER   ";
        case LogRole::DKI:          return "DKI      ";
        case LogRole::DKB:          return "DKB      ";
        case LogRole::DKZ:          return "DKZ      ";
        case LogRole::EKH:          return "EKH      ";
        case LogRole::KLIENT:       return "KLIENT   ";
        case LogRole::VIP:          return "VIP      ";
        case LogRole::SIGNAL:       return "SIGNAL   ";
        case LogRole::SYSTEM:       return "SYSTEM   ";
    }
    return "         ";
}

bool Logger::WriteAll(int fd, const char *data, size_t len, IErrorReporter *reporter)
{
    size_t total = 0;
    while (total < len)
    {
        ssize_t n = write(fd, data + total, len - total);

        if (n > 0)
        {
            total += static_cast<size_t>(n);
        }
        else if (n == 0)
        {
            return false;
        }
        if (n == -1 && errno == EINTR)
        {
            continue;
        }
        if (n == -1)
        {
            ReportIPCError(reporter, "Nie udało się zapisać tekstu!", "FILE", errno);
            return false;
        }
    }
    return true;
}

std::string Logger::FormatTimeStamp() const
{
    int totalMin = (m_state->config.openHour * 60 + m_state->currentSimMinute) % (24 * 60);

    char buf[16];

    snprintf(buf, sizeof(buf), "%02d:%02d", totalMin / 60, totalMin % 60);

    return std::string(buf);
}
