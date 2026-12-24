#pragma once
#include "Error.h"
#include "MessageQueue.h"

struct ErrorMessage
{
    long type;
    ErrorData data;
};

class ErrorSender : public IErrorReporter
{
public:
    explicit ErrorSender(int msgid) : m_queue(msgid, nullptr) {}

    bool Send(const ErrorData& data) override
    {
        ErrorMessage message{};

        message.type = ERROR_MESSAGE_TYPE;
        message.data = data;

        switch (m_queue.Push(message))
        {
            case IPCStatus::OK:
            {
                return true;
            }   
            default:
            {
                FallbackError(data);
                return false;
            }
        }
    }

    bool IsValid() const
    {
        return m_queue.IsValid();
    }

private:
    MessageQueue m_queue;
};