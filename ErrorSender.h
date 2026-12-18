#pragma once
#include "Error.h"
#include <cerrno>
#include <cstdio>
#include <sys/msg.h>

struct ErrorMessage
{
    long type;
    ErrorData data;
};

class ErrorSender
{
public:
    explicit ErrorSender(int msgid) : m_msgid(msgid) {}

    bool Send(const ErrorData& data)
    {
        ErrorMessage message{};

        message.type = ERROR_MESSAGE_TYPE;
        message.data = data;

        int result = 0;

        do
        {
            result = msgsnd(
                m_msgid,
                &message,
                sizeof(message.data),
                0
            );
        } while (result == -1 && errno == EINTR);

        if (result == -1)
        {
            int saved_errno = errno;

            ErrorData fallback{};

            snprintf(
                fallback.msg,
                sizeof(fallback.msg),
                "Failed to send error message"
            );

            snprintf(
                fallback.type,
                sizeof(fallback.type),
                "IPC"
            );

            fallback.errno_code = saved_errno;
            fallback.severity = 3;
            fallback.pid = getpid();

            FallbackError(data);
            FallbackError(fallback);

            return false;
        }

        return true;
    }

private:
    int m_msgid;
};