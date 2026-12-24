#pragma once
#include "ErrorSender.h"
#include "IPCCommon.h"
#include <sys/msg.h>
#include <sys/ipc.h>
#include <cerrno>
#include <type_traits>

class MessageQueue
{
public:
    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;
    explicit MessageQueue(ErrorSender* sender) : m_sender(sender) 
    {
        IPCStatus status;
        m_isOwner = true;

        while ((status = Create()) == IPCStatus::INTERRUPTED) {}

        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się utworzyć kolejki komunikatów!", "IPC", errno);

            Cleanup();
            return;
        }
    }

    MessageQueue(int msgid, ErrorSender* sender) : m_sender(sender) 
    {
        IPCStatus status;
        m_isOwner = false;

        while ((status = Attach(msgid)) == IPCStatus::INTERRUPTED) {}

        if (status != IPCStatus::OK)
        {
            ReportIPCError(m_sender, "Nie udało się podłączyć do kolejki komunikatów!", "IPC", errno);
            
            Cleanup();
            return;
        }
    }

    ~MessageQueue() { Cleanup(); }

    template <typename MsgT>
    IPCStatus Push(const MsgT& msg, bool nonBlocking = false, bool interruptible = false) 
    {
        static_assert(std::is_trivially_copyable<MsgT>::value && sizeof(MsgT) > sizeof(long), "MsgT musi być POD");
        IPCStatus status;

        while ((status = Send(msg, nonBlocking)) == IPCStatus::INTERRUPTED && interruptible = false) {}

        if (status == IPCStatus::ERROR)
        {
            ReportIPCError(m_sender, "Nie udało się wysłać komunikatu!", "IPC", errno);
        }
        if (status != IPCStatus::OK)
        {
            return status;
        }

        return IPCStatus::OK;
    }

    template <typename MsgT>
    IPCStatus Pop(MsgT& msg, long msgType, bool nonBlocking = false, bool interruptible = false) 
    {
        static_assert(std::is_trivially_copyable<MsgT>::value && sizeof(MsgT) > sizeof(long), "MsgT musi być POD");
        IPCStatus status;

        while ((status = Receive(msg, msgType, nonBlocking)) == IPCStatus::INTERRUPTED && interruptible = false) {}

        if (status == IPCStatus::ERROR)
        {
            ReportIPCError(m_sender, "Nie udało się odebrać komunikatu!", "IPC", errno);
        }
        if (status != IPCStatus::OK)
        {
            return status;
        }

        return IPCStatus::OK;
    }

    int GetId() const
    {
        return m_msgid;
    }

    bool IsValid() const
    {
        return m_msgid != -1;
    }

private:
    IPCStatus Create() 
    {
        m_msgid = msgget(IPC_PRIVATE, IPC_CREAT|0600);

        if (m_msgid == -1)
        {
            return ErrnoToStatus(errno);
        }

        return IPCStatus::OK;
    }

    IPCStatus Attach(int msgid) 
    {
        struct msqid_ds arg{};

        int result = msgctl(msgid, IPC_STAT, &arg);

        if (result == -1)
        {
            return ErrnoToStatus(errno);
        }

        m_msgid = msgid;

        return IPCStatus::OK;
    }


    template <typename MsgT>
    IPCStatus Send(const MsgT& msg, bool nonBlocking = false)
    {
        static_assert(std::is_trivially_copyable<MsgT>::value && sizeof(MsgT) > sizeof(long), "MsgT musi być POD");

        if (m_msgid == -1)
        {
            errno = EINVAL;
            return IPCStatus::ERROR;
        }

        int result = msgsnd(m_msgid, &msg, sizeof(MsgT) - sizeof(long), nonBlocking ? IPC_NOWAIT : 0);

        if (result == -1)
        {
            return ErrnoToStatus(errno);
        }

        return IPCStatus::OK;
    }

    template <typename MsgT>
    IPCStatus Receive(MsgT& msg, long msgType = 0, bool nonBlocking = false)
    {
        static_assert(std::is_trivially_copyable<MsgT>::value && sizeof(MsgT) > sizeof(long), "MsgT musi być POD");

        if (m_msgid == -1)
        {
            errno = EINVAL;
            return IPCStatus::ERROR;
        }

        ssize_t result = msgrcv(m_msgid, &msg, sizeof(MsgT) - sizeof(long), msgType, nonBlocking ? IPC_NOWAIT : 0);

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
            ReportIPCError(m_sender, "Nie udało się usunąć kolejki komunikatów!", "IPC", errno);
        }

        m_msgid = -1;
        m_isOwner = false;
    }

    IPCStatus CleanupDelete() 
    {
        if (m_msgid != -1 && m_isOwner)
        {
            int result = msgctl(m_msgid, IPC_RMID, nullptr);

            if (result == -1)
            {
                return ErrnoToStatus(errno);
            }

            m_msgid = -1;
            m_isOwner = false;
        }

        return IPCStatus::OK;
    }

private:
    int m_msgid = -1;
    bool m_isOwner = false;

    ErrorSender* m_sender = nullptr;


};