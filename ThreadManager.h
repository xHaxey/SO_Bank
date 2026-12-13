#pragma once
#include "ErrorSender.h"
#include <unistd.h>
#include <pthread.h>
#include <vector>
#include <errno.h>

class ThreadManager
{
public:
    explicit ThreadManager(ErrorSender& sender) : m_sender(sender) {};
    ThreadManager(const ThreadManager&) = delete;
    ThreadManager& operator=(const ThreadManager&) = delete;
    ~ThreadManager() 
    {
        // TO DO: dodać zatrzymanie jakich kolwiek wątków nieskończonych
        // jak np. wątek do odbierania komunikatów błędów
        // inaczej JoinAll() może zablokować destruktor
        JoinAll();
    };

    bool CreateThread(void* (*function)(void*), void* argument)
    {
        try
        {
            m_threads.reserve(m_threads.size() + 1);
        }
        catch(std::exception& e)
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

        pthread_t thread;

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

        m_threads.push_back(thread);

        return true;
    }

    bool JoinAll()
    {
        bool success = true;

        auto it = m_threads.begin();

        while (it != m_threads.end())
        {
            int result = pthread_join(*it, nullptr);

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
    ErrorSender& m_sender;
    std::vector<pthread_t> m_threads;
};