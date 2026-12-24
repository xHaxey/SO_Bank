#pragma once
#include "Error.h"
#include <pthread.h>

class MutexGuard
{
public:
    MutexGuard(const MutexGuard&) = delete;
    MutexGuard& operator=(const MutexGuard&) = delete;
    MutexGuard(pthread_mutex_t& mutex) : m_mutex(mutex)
    {
        int result = pthread_mutex_lock(&m_mutex);

        if (result != 0)
        {
            FallbackError(MakeError("Nie udało się zablokować mutexa!", "MUTEX", 3, result));
            return;
        }

        m_locked = true;
    }

    ~MutexGuard()
    {
        if (m_locked)
        {
            int result = pthread_mutex_unlock(&m_mutex);

            if (result != 0)
            {
                FallbackError(MakeError("Nie udało się odblokować mutexa!", "MUTEX", 3, result));
            }

            m_locked = false;
        }
    }

    bool IsLocked() const
    {
        return m_locked;
    }

    void Unlock()
    {
        if (m_locked)
        {
            int result = pthread_mutex_unlock(&m_mutex);

            if (result != 0)
            {
                FallbackError(MakeError("Nie udało się odblokować mutexa!", "MUTEX", 3, result));
            }

            m_locked = false;
        }
    }

private:
    pthread_mutex_t& m_mutex;
    bool m_locked = false;
};