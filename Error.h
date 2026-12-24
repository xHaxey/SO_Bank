#pragma once
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <cerrno>

constexpr long ERROR_MESSAGE_TYPE = 1;
constexpr long ERROR_STOP_TYPE = 2;

struct ErrorData
{
    char msg[256];
    char type[16];

    int errno_code;
    int severity;
    pid_t pid;
};

class Error
{
public:
    Error(const ErrorData& data) : m_data(data) {}

    const char* GetMessage() const
    {
        return m_data.msg;
    }

    const char* GetType() const
    {
        return m_data.type;
    }

    int GetErrno() const
    {
        return m_data.errno_code;
    }

    int GetSeverity() const
    {
        return m_data.severity;
    }

    pid_t GetPid() const
    {
        return m_data.pid;
    }

    std::string GetError() const
    {
        if (!isatty(STDERR_FILENO))
        {
            return "--> " + std::string(m_data.msg) + "\n[" + m_data.type + "]: " + strerror(m_data.errno_code) + "\n";
        }

        switch(m_data.severity)
        {
            case 1: return "\033[38;2;250;204;21m--> [" + std::to_string(m_data.pid) + "] " + std::string(m_data.msg) + "\n[" + m_data.type + "]: " + strerror(m_data.errno_code) + "\033[0m\n";
            case 2: return "\033[38;2;251;146;60m--> [" + std::to_string(m_data.pid) + "] " + std::string(m_data.msg) + "\n[" + m_data.type + "]: " + strerror(m_data.errno_code) + "\033[0m\n";
            case 3: return "\033[1;38;2;239;68;68m--> [" + std::to_string(m_data.pid) + "] " + std::string(m_data.msg) + "\n[" + m_data.type + "]: " + strerror(m_data.errno_code) + "\033[0m\n";
            default: return "--> [" + std::to_string(m_data.pid) + "] " + std::string(m_data.msg) + "\n[" + m_data.type + "]: " + strerror(m_data.errno_code) + "\n";
        }
    }

private:
    ErrorData m_data;
};

class IErrorReporter
{
public:
    virtual ~IErrorReporter() = default;
    virtual bool Send(const ErrorData& data) = 0;
};

inline void FallbackError(const ErrorData& data)
{
    fprintf(stderr,
        "[PID: %ld] [%.*s] %.*s\n",
        static_cast<long>(data.pid),
        static_cast<int>(sizeof(data.type)),
        data.type,
        static_cast<int>(sizeof(data.msg)),
        data.msg
    );

    if (data.errno_code > 0)
    {
        fprintf(stderr,
            "System error: %s\n",
            strerror(data.errno_code)
        );
    }
}

inline ErrorData MakeError_errno(const char* msg, const char* type, int severity)
{
    ErrorData data{};
    data.errno_code = errno;

    snprintf(data.msg, sizeof(data.msg), "%s", msg);
    snprintf(data.type, sizeof(data.type), "%s", type);

    data.severity = severity;
    data.pid = getpid();

    return data;
}

inline ErrorData MakeError(const char* msg, const char* type, int severity, int saved_errno)
{
    ErrorData data{};
    data.errno_code = saved_errno;

    snprintf(data.msg, sizeof(data.msg), "%s", msg);
    snprintf(data.type, sizeof(data.type), "%s", type);

    data.severity = severity;
    data.pid = getpid();

    return data;
}