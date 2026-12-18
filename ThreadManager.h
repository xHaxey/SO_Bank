#pragma once
#include "ErrorSender.h"
#include <cerrno>
#include <cstdio>
#include <exception>
#include <pthread.h>
#include <unistd.h>
#include <vector>

class ThreadManager
{
public:
    using StopCallback = void (*)(void*);

    explicit ThreadManager(ErrorSender& sender) : m_sender(sender) {}
    ThreadManager(const ThreadManager&) = delete;
    ThreadManager& operator=(const ThreadManager&) = delete;
    ~ThreadManager()
    {
        StopAll();
        JoinAll();
    }

    bool CreateThread(
        void* (*function)(void*),
        void* argument,
        StopCallback stopCallback = nullptr,
        void* stopArgument = nullptr)
    {
        try
        {
            m_threads.reserve(m_threads.size() + 1);
        }
        catch (const std::exception& e)
        {
            ErrorData data{};

            snprintf(data.msg, sizeof(data.msg), "Failed to reserve memory for pthread_t: %s", e.what());

            snprintf(data.type, sizeof(data.type), "ALLOC");

            data.errno_code = 0;
            data.severity = 2;
            data.pid = getpid();

            m_sender.Send(data);

            return false;
        }

        pthread_t thread{};

        int result = pthread_create(
            &thread,
            nullptr,
            function,
            argument
        );

        if (result != 0)
        {
            errno = result;

            ErrorData data{};

            snprintf(data.msg, sizeof(data.msg), "Failed to create thread");

            snprintf(data.type, sizeof(data.type), "THREAD");

            data.errno_code = result;
            data.severity = 2;
            data.pid = getpid();

            m_sender.Send(data);

            return false;
        }

        m_threads.push_back(ManagedThread{thread, stopCallback, stopArgument});

        return true;
    }

    void StopAll()
    {
        for (auto& entry : m_threads)
        {
            if (entry.stopCallback != nullptr)
            {
                entry.stopCallback(entry.stopArgument);
            }
        }
    }

    bool JoinAll()
    {
        bool success = true;

        auto it = m_threads.begin();

        while (it != m_threads.end())
        {
            int result = pthread_join(it->handle, nullptr);

            if (result == 0)
            {
                it = m_threads.erase(it);
            }
            else
            {
                ErrorData data{};

                snprintf(data.msg, sizeof(data.msg), "Failed to join thread");

                snprintf(data.type, sizeof(data.type), "THREAD");

                data.errno_code = result;
                data.severity = 2;
                data.pid = getpid();

                m_sender.Send(data);

                success = false;
                ++it;
            }
        }

        return success;
    }

private:
    struct ManagedThread
    {
        pthread_t handle;
        StopCallback stopCallback;
        void* stopArgument;
    };

    ErrorSender& m_sender;
    std::vector<ManagedThread> m_threads;
};