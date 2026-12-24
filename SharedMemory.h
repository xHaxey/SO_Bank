#pragma once
#include "Error.h"
#include "IPCCommon.h"
#include <sys/shm.h>
#include <type_traits>
#include <cerrno>
#include <cstring>

template <typename T>
class SharedMemory
{
    static_assert(std::is_trivially_copyable<T>::value, "T musi być POD");
public:
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;
    explicit SharedMemory(IErrorReporter* sender) : m_sender(sender) 
    {
        m_isOwner = true;
        IPCStatus status;

        while ((status = Create()) == IPCStatus::INTERRUPTED) {}
        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się stworzyć pamięci współdzielonej!", "IPC", errno);

            Cleanup();
            return;
        }

        while ((status = Attach()) == IPCStatus::INTERRUPTED) {}
        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się podłączyć pamięci współdzielonej!", "IPC", errno);

            Cleanup();
            return;
        }
            
        std::memset(m_data, 0, sizeof(T));
    }

    SharedMemory(int shmid, IErrorReporter* sender) : m_shmid(shmid), m_sender(sender)
    {
        m_isOwner = false;
        IPCStatus status;

        while ((status = Attach()) == IPCStatus::INTERRUPTED) {}
        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się podłączyć pamięci współdzielonej!", "IPC", errno);

            Cleanup();
            return;
        }
    }

    ~SharedMemory() 
    {
        Cleanup();
    }

    T* Data()
    {
        return m_data;
    }

    int GetId() const 
    {
        return m_shmid;
    }

    bool IsValid() const  
    {
        return m_shmid != -1 && m_data != nullptr;
    }


private:
    IPCStatus Create() 
    {
        m_shmid = shmget(IPC_PRIVATE, sizeof(T), IPC_CREAT|0600);        

        if (m_shmid == -1)
        {
            return ErrnoToStatus(errno);
        }

        return IPCStatus::OK;
    }

    IPCStatus Attach() 
    {
        void* ptr = shmat(m_shmid, nullptr, 0);

        if (ptr == reinterpret_cast<void*>(-1))
        {
            return ErrnoToStatus(errno);
        }

        m_data = reinterpret_cast<T*>(ptr);

        return IPCStatus::OK;
    }

    IPCStatus CleanupAttach()
    {
        if (m_data != nullptr)
        {
            int result = shmdt(m_data);

            if (result == -1)
            {
                return ErrnoToStatus(errno);
            }
        }

        m_data = nullptr;

        return IPCStatus::OK;
    }

    IPCStatus CleanupDelete()
    {
        if (m_isOwner && m_shmid != -1)
        {
            int result = shmctl(m_shmid, IPC_RMID, nullptr);

            if (result == -1)
            {
                return ErrnoToStatus(errno);
            }
        }

        m_shmid = -1;
        m_isOwner = false;

        return IPCStatus::OK;
    }

    void Cleanup()
    {
        IPCStatus status;
        while ((status = CleanupAttach()) == IPCStatus::INTERRUPTED) {}

        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się odłączyć pamięci współdzielonej!","IPC", errno);
        }

        while ((status = CleanupDelete()) == IPCStatus::INTERRUPTED) {}

        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się usunąć pamięci współdzielonej!", "IPC", errno);
        }

        m_data = nullptr;
        m_shmid = -1;
        m_isOwner = false;
    }

private:
    int m_shmid = -1;
    T* m_data = nullptr;
    
    bool m_isOwner = false;

    IErrorReporter* m_sender = nullptr;    
};