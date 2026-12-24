#pragma once
#include "Error.h"
#include "ThreadManager.h"
#include "MessageQueue.h"
#include "ErrorSender.h"
#include "MutexGuard.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

class ErrorHandler
{
public:
    ErrorHandler() : m_queue(nullptr)
    {
        if (!m_queue.IsValid())
        {
            return;
        }

        int result = pthread_mutex_init(&m_mutex, nullptr);

        if (result != 0)
        {
            FallbackError(MakeError("Nie udało się zainicjalizować mutexa!", "MUTEX", 3, result));
            return;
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
                FallbackError(MakeError("Nie udało się usunąć mutexa!", "MUTEX", 3, result));
            }
        }
    }

    ErrorHandler(const ErrorHandler&) = delete;
    ErrorHandler& operator=(const ErrorHandler&) = delete;

    int GetQueueId() const
    {
        return m_queue.GetId();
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

        switch (m_queue.Push(message))
        {
            case IPCStatus::OK:
            {
                m_running = false;
                return true;
            }
            default:
            {
                return false;
            }
        }
    }

    void PrintErrors()
    {
        MutexGuard guard(m_mutex);

        if (!guard.IsLocked())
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
            std::string msg = "Failed to print errors: ";
            msg += e.what();

            FallbackError(MakeError(msg.c_str(), "ERROR", 3, 0));
            return;
        }
    }

    bool IsValid() const
    {
        return m_queue.IsValid() && m_mutexInitialized;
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

    void ReceiveErrors()
    {
        ErrorMessage message{};

        while(true)
        {
            IPCStatus status = m_queue.Pop(message, 0, false, false);

            if (status != IPCStatus::OK)
            {
                break;
            }

            if (message.type == ERROR_STOP_TYPE)
            {
                break;
            }

            if (message.data.severity > 1)
            {
                Error err(message.data);
                std::string text = err.GetError();
                std::cerr.write(text.c_str(), static_cast<std::streamsize>(text.size()));
                std::cerr.flush();
                continue;
            }

            MutexGuard lock(m_mutex);
            if (!lock.IsLocked())
            {
                break;
            }

            try
            {
                m_errors.emplace_back(message.data);
            }
            catch(const std::exception& e)
            {
                std::string msg = "Nie udało się przechować błędu: ";
                msg += e.what();

                FallbackError(MakeError(msg.c_str(), "ALLOC", 3, 0));
                break;
            }
        }
    }

private:
    MessageQueue m_queue;

    bool m_running = false;

    pthread_mutex_t m_mutex{};
    bool m_mutexInitialized = false;

    std::vector<Error> m_errors;
};