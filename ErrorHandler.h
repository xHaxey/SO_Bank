#pragma once
#include "Error.h"
#include "ThreadManager.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/msg.h>
#include <vector>

class ErrorHandler
{
public:
    ErrorHandler() 
    {
        m_msgid = msgget(IPC_PRIVATE, IPC_CREAT | 0600);

        if (m_msgid == -1)
        {
            int saved_errno = errno;

            ErrorData data{};

            snprintf(data.msg, sizeof(data.msg), "Failed to create error message queue");

            snprintf(data.type, sizeof(data.type), "IPC");

            data.errno_code = saved_errno;
            data.severity = 3;
            data.pid = getpid();

            FallbackError(data);

            throw std::runtime_error("msgget failed");
        }

        int result = pthread_mutex_init(&m_mutex, nullptr);

        if (result != 0)
        {
            ErrorData data{};

            snprintf(data.msg, sizeof(data.msg), "Failed to create error mutex");

            snprintf(data.type, sizeof(data.type), "MUTEX");

            data.errno_code = result;
            data.severity = 3;
            data.pid = getpid();

            FallbackError(data);

            msgctl(m_msgid, IPC_RMID, nullptr);

            throw std::runtime_error("pthread_mutex_init failed");
        }

        m_mutexInitialized = true;
    }

    ~ErrorHandler()
    {
        if (m_mutexInitialized)
        {
            int result = pthread_mutex_destroy(&m_mutex);

            if (result != 0)
            {
                ReportMutexError("Failed to destroy mutex", result);
            }
        }

        if (m_msgid != -1)
        {
            if (msgctl(m_msgid, IPC_RMID, nullptr) == -1)
            {
                int saved_errno = errno;

                ErrorData data{};

                snprintf(data.msg, sizeof(data.msg), "Failed to remove error message queue");

                snprintf(data.type, sizeof(data.type), "IPC");

                data.errno_code = saved_errno;
                data.severity = 3;
                data.pid = getpid();

                FallbackError(data);
            }
        }
    }

    ErrorHandler(const ErrorHandler&) = delete;
    ErrorHandler& operator=(const ErrorHandler&) = delete;

    int GetQueueId() const
    {
        return m_msgid;
    }

    bool Start(ThreadManager& manager)
    {
        if (m_running)
        {
            return false;
        }

        if (!manager.CreateThread(
                ErrorHandler::ThreadEntry,
                this,
                ErrorHandler::StopEntry,
                this))
        {
            return false;
        }

        m_running = true;
        return true;
    }

    bool Stop()
    {
        if (!m_running)
        {
            return true;
        }

        ErrorMessage message{};

        message.type = ERROR_STOP_TYPE;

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

        if (result == 0)
        {
            m_running = false;
            return true;
        }

        return false;
    }

    void PrintErrors()
    {
        if (!LockMutex())
        {
            return;
        }

        try
        {
            for (const Error& error : m_errors)
            {
                std::cerr << error.GetError();
            }
        }
        catch (const std::exception& e)
        {
            UnlockMutex();

            ErrorData data{};

            snprintf(data.msg, sizeof(data.msg), "Failed to print errors: %s", e.what());
            snprintf(data.type, sizeof(data.type), "ERROR");

            data.errno_code = 0;
            data.severity = 3;
            data.pid = getpid();

            FallbackError(data);
            return;
        }

        UnlockMutex();
    }


private:
    static void* ThreadEntry(void* argument)
    {
        ErrorHandler* handler = static_cast<ErrorHandler*>(argument);

        handler->ReceiveErrors();

        return nullptr;
    }

    static void StopEntry(void* argument)
    {
        ErrorHandler* handler = static_cast<ErrorHandler*>(argument);
        if (handler != nullptr)
        {
            handler->Stop();
        }
    }

    bool LockMutex()
    {
        int result = pthread_mutex_lock(&m_mutex);

        if (result != 0)
        {
            ReportMutexError("Failed to lock error mutex", result);

            return false;
        }

        return true;
    }

    bool UnlockMutex()
    {
        int result = pthread_mutex_unlock(&m_mutex);

        if (result != 0)
        {
            ReportMutexError("Failed to unlock error mutex", result);

            return false;
        }

        return true;
    }

    static void ReportMutexError(const char* message, int errorCode)
    {
        ErrorData data{};

        snprintf(data.msg, sizeof(data.msg), "%s", message);

        snprintf(data.type, sizeof(data.type), "MUTEX");

        data.errno_code = errorCode;
        data.severity = 3;
        data.pid = getpid();

        FallbackError(data);
    }

    void ReceiveErrors()
    {
        ErrorMessage message{};

        while(true)
        {
            ssize_t result = msgrcv(
                m_msgid,
                &message,
                sizeof(message.data),
                0,
                0
            );

            if (result == -1)
            {
                if (errno == EINTR)
                {
                    continue;
                }

                int saved_errno = errno;

                ErrorData data{};

                snprintf(data.msg, sizeof(data.msg), "Failed to read error queue");

                snprintf(data.type, sizeof(data.type), "IPC");

                data.errno_code = saved_errno;
                data.severity = 3;
                data.pid = getpid();

                FallbackError(data);
                break;
            }

            if (message.type == ERROR_STOP_TYPE)
            {
                break;
            }

            if (result != sizeof(ErrorData))
            {
                continue;
            }

            if (!LockMutex())
            {
                break;
            }

            try
            {
                m_errors.emplace_back(message.data);
            }
            catch(const std::exception& e)
            {
                UnlockMutex();

                ErrorData data{};

                snprintf(data.msg, sizeof(data.msg), "Failed to store error: %s", e.what());

                snprintf(data.type, sizeof(data.type), "IPC");

                data.errno_code = 0;
                data.severity = 3;
                data.pid = getpid();

                FallbackError(data);
                break;
            }

            if (!UnlockMutex())
            {
                break;
            }
        }
    }

private:
    int m_msgid = -1;

    bool m_running = false;

    pthread_mutex_t m_mutex{};
    bool m_mutexInitialized = false;
    std::vector<Error> m_errors;

};