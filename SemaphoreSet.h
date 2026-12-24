#pragma once
#include "Error.h"
#include "IPCCommon.h"
#include <sys/sem.h>
#include <sys/ipc.h>
#include <cerrno>
#include <vector>

union semun 
{
    int              val;    /* SETVAL */
    struct semid_ds *buf;    /* IPC_STAT, IPC_SET */
    unsigned short  *array;  /* GETALL, SETALL */
    struct seminfo  *__buf;  /* IPC_INFO (specyficzne dla Linuksa) */
};

class SemaphoreSet
{
public:
    SemaphoreSet(const SemaphoreSet&) = delete;
    const SemaphoreSet& operator=(const SemaphoreSet&) = delete;
    SemaphoreSet(const std::vector<unsigned short>& init_values, IErrorReporter* sender) : m_sender(sender)
    {
        if (init_values.empty())
        {
            return;
        }

        m_isOwner = true;
        IPCStatus status;

        while ((status = Create(init_values.size())) == IPCStatus::INTERRUPTED) {}

        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się utworzyć zbioru semaforów!", "IPC", errno);

            Cleanup();
            return;
        }

        while ((status = SetValues(init_values)) == IPCStatus::INTERRUPTED) {}

        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się ustawić wartości początkowych zbioru semaforów!", "IPC", errno);

            Cleanup();
            return;
        }
    }

    SemaphoreSet(int semid, IErrorReporter* sender) : m_semid(semid), m_sender(sender)
    {
        m_isOwner = false;
        IPCStatus status;

        while ((status = Attach(semid)) == IPCStatus::INTERRUPTED) {}

        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się podłączyć pod zbiór semaforów!", "IPC", errno);

            Cleanup();
            return;
        }
    }

    ~SemaphoreSet() 
    {
        Cleanup();
    }

    IPCStatus Pop(unsigned short index, short amount = 1, bool interruptible = false) 
    {
        if (amount <= 0)
        {
            errno = EINVAL;
            return IPCStatus::ERROR;
        }

        IPCStatus status;

        struct sembuf operation;
        operation.sem_flg = 0;
        operation.sem_num = index;
        operation.sem_op = -amount;

        while ((status = Operation(operation)) == IPCStatus::INTERRUPTED && interruptible == false) {}

        if (status == IPCStatus::ERROR)
        {
            ReportIPCError(m_sender, "Nie udało się wykonać operacji pop na semaforze!", "IPC", errno);   
        }
        if (status != IPCStatus::OK)
        {
            return status;
        }

        return IPCStatus::OK;
    }

    IPCStatus TryPop(unsigned short index, short amount = 1) 
    {
        if (amount <= 0)
        {
            errno = EINVAL;
            return IPCStatus::ERROR;
        }

        IPCStatus status;

        struct sembuf operation;
        operation.sem_flg = IPC_NOWAIT;
        operation.sem_num = index;
        operation.sem_op = -amount;

        while ((status = Operation(operation)) == IPCStatus::INTERRUPTED) {}

        if (status == IPCStatus::ERROR)
        {
            ReportIPCError(m_sender, "Nie udało się wykonać operacji pop na semaforze!", "IPC", errno);   
        }
        if (status != IPCStatus::OK)
        {
            return status;
        }

        return IPCStatus::OK;
    }

    IPCStatus Push(unsigned short index, short amount = 1) 
    {
        if (amount <= 0)
        {
            errno = EINVAL;
            return IPCStatus::ERROR;
        }

        IPCStatus status;

        struct sembuf operation;
        operation.sem_flg = 0;
        operation.sem_num = index;
        operation.sem_op = +amount;

        while ((status = Operation(operation)) == IPCStatus::INTERRUPTED) {}

        if (status == IPCStatus::ERROR)
        {
            ReportIPCError(m_sender, "Nie udało się wykonać operacji push na semaforze!", "IPC", errno);   
        }
        if (status != IPCStatus::OK)
        {
            return status;
        }

        return IPCStatus::OK;
    }

    int GetId() const
    {
        return m_semid;
    }

    bool IsValid() const
    {
        return m_semid != -1;
    }

private:
    IPCStatus Create(int count) 
    {
        m_semid = semget(IPC_PRIVATE, count, IPC_CREAT|0600);

        if (m_semid == -1)
        {
            return ErrnoToStatus(errno);
        }

        return IPCStatus::OK;
    }

    IPCStatus SetValues(const std::vector<unsigned short>& init_values)
    {
        union semun arg;

        for (size_t i = 0; i < init_values.size(); i++)
        {
            arg.val = init_values[i];
            int result = semctl(m_semid, i, SETVAL, arg);

            if (result == -1)
            {
                return ErrnoToStatus(errno);
            }
        }

        return IPCStatus::OK;
    }

    IPCStatus Attach(int semid) 
    {
        struct semid_ds ds{};
        union semun arg;
        arg.buf = &ds;

        int result = semctl(semid, 0, IPC_STAT, arg);

        if (result == -1)
        {
            return ErrnoToStatus(errno);
        }

        m_semid = semid;

        return IPCStatus::OK;
    }

    IPCStatus Operation(struct sembuf operation)
    {
        if (m_semid == -1)
        {
            errno = EINVAL;
            return IPCStatus::ERROR;
        }

        int result = semop(m_semid, &operation, 1);

        if (result == -1)
        {
            return ErrnoToStatus(errno);
        }

        return IPCStatus::OK;
    }

    void Cleanup() 
    {
        IPCStatus status;
        while ((status = CleanupDelete()) == IPCStatus::INTERRUPTED) {}
        
        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się usunąć zbioru semaforów!", "IPC", errno);
        }

        m_semid = -1;
        m_isOwner = false;
    }

    IPCStatus CleanupDelete() 
    {
        if (m_semid != -1 && m_isOwner)
        {
            int result = semctl(m_semid, 0, IPC_RMID);

            if (result == -1)
            {
                return ErrnoToStatus(errno);
            }

            m_semid = -1;
            m_isOwner = false;
        }

        return IPCStatus::OK;
    }

private:
    int m_semid = -1;
    bool m_isOwner = false;

    IErrorReporter* m_sender = nullptr;
};

class SemLockGuard
{
public:
    SemLockGuard(const SemLockGuard&) = delete;
    SemLockGuard& operator=(const SemLockGuard&) = delete;
    SemLockGuard(SemaphoreSet& sems, unsigned short index, short amount = 1, bool interruptible = false) : m_sems(sems), m_index(index), m_amount(amount)
    {
        m_status = m_sems.Pop(m_index, m_amount, interruptible);
        m_locked = (m_status == IPCStatus::OK);
    }

    ~SemLockGuard()
    {
        if (m_locked)
        {
            m_sems.Push(m_index, m_amount);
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
            m_sems.Push(m_index, m_amount);

            m_locked = false;
        }
    }

    IPCStatus GetStatus() const
    {
        return m_status;
    }

private:
    SemaphoreSet& m_sems;
    IPCStatus m_status = IPCStatus::ERROR;
    unsigned short m_index = 0;
    short m_amount = 1;
    bool m_locked = false;
};