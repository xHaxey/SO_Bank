#pragma once
#include "Globals.h"
#include "ErrorSender.h"
#include "SharedMemory.h"
#include "SemaphoreSet.h"
#include "Logger.h"
#include "BankIPC.h"
#include <unistd.h>

static TicketReplyMsg ProcessTicket(
    TicketRequestMsg msg, 
    SharedMemory<BankState>& state, 
    SemaphoreSet& sems, 
    int myId
)
{
    TicketReplyMsg msgOut{};

    msgOut.mType = msg.clientPid;
    msgOut.assignedStation = msg.targetStation;

    SemLockGuard lock(sems, SEM_SHM_MUTEX);

    if (!lock.IsLocked())
    {
        return msgOut;
    }

    if (msg.targetStation < 0 || msg.targetStation >= NUM_STATIONS)
    {
        return msgOut;
    }

    if (state.Data()->biletQueueLen[myId] > 0)
    {
        state.Data()->biletQueueLen[myId]--;
    }

    if (state.Data()->evacuation)
    {
        msgOut.rejectReason = (int)TicketRejectReason::EVACUATION;
    }
    else if (state.Data()->closingTime || !state.Data()->bankOpen)
    {
        msgOut.rejectReason = (int)TicketRejectReason::BANK_CLOSED;
    }
    else if (state.Data()->activeWorkers[msg.targetStation] <= 0)
    {
        msgOut.rejectReason = (int)TicketRejectReason::STATION_CLOSED;
    }
    else if (state.Data()->remainingLimit[msg.targetStation] == 0)
    {
        msgOut.rejectReason = (int)TicketRejectReason::LIMIT_EXHAUSTED;
    }
    else
    {
        msgOut.granted = true;

        if (state.Data()->remainingLimit[msg.targetStation] > 0)
        {
            state.Data()->remainingLimit[msg.targetStation]--;
        }
        msgOut.ticketNumber = ++state.Data()->nextTicketNumber;
    }
    
    return msgOut;
}

class BiletSharedState
{
public:
    BiletSharedState(int myId, SemIndex SEMAFOR) : myId(myId), SEMAFOR(SEMAFOR) {}

    bool evacuation = 0;
    bool closing = 0;
    int qLen = 0;
    int myState = 0;
    int myId = -1;
    SemIndex SEMAFOR;
};

class BiletState
{
public:
    BiletState(BiletSharedState* shared) : shared(shared) {}
    virtual ~BiletState() {}

    virtual IPCStatus Run(
        SemaphoreSet& sems, 
        Logger& logger,
        MessageQueue& queue,
        MessageQueue& replyQueue,
        SharedMemory<BankState>& state
    ) = 0;

    BiletSharedState* shared = nullptr;
};

class BiletomatOpen : public BiletState
{
public:
    BiletomatOpen(BiletSharedState* shared) : BiletState(shared) {}
    ~BiletomatOpen() {}

    IPCStatus Run(
        SemaphoreSet& sems, 
        Logger& logger,
        MessageQueue& queue,
        MessageQueue& replyQueue,
        SharedMemory<BankState>& state
    ) override
    {
        TicketRequestMsg request{};

        IPCStatus status = queue.Pop(request, 0, false, true);

        switch (status)
        {
            case IPCStatus::OK: break;
            default: return status;
        }
        
        TicketReplyMsg reply = ProcessTicket(request, state, sems, shared->myId);

        replyQueue.Push(reply);

        int biletId = shared->myId + 1;
        std::string logLine;
        if (reply.granted)
        {
            logLine = "[#" + std::to_string(biletId);
            logLine += "] bilet #" + std::to_string(reply.ticketNumber);
            logLine += " dla PID " + std::to_string(request.clientPid);
            logLine += "-> ";
            logLine += StationName((StationType)reply.assignedStation);
        }
        else
        {
            logLine = "[#" + std::to_string(biletId);
            logLine += "] dla PID " + std::to_string(request.clientPid);
            logLine += " -> Powód odrzucenia: " + std::to_string(reply.rejectReason);

        }
        logger.Log(LogRole::BILETOMAT, logLine);
        usleep(50000);

        return IPCStatus::OK;
    }
};

class BiletomatSleeping : public BiletState
{
public:
    BiletomatSleeping(BiletSharedState* shared) : BiletState(shared) {}
    ~BiletomatSleeping() {}

    IPCStatus Run(
        SemaphoreSet& sems, 
        Logger& logger,
        MessageQueue& queue,
        MessageQueue& replyQueue,
        SharedMemory<BankState>& state
    ) override
    {
        IPCStatus status = sems.Pop(shared->SEMAFOR, 1, true);

        switch(status)
        {
            case IPCStatus::OK: 
                logger.Log(LogRole::BILETOMAT, "Biletomat wybudzony");
                return IPCStatus::OK;
            default: return status;
        }
    }
};

class Biletomat
{
public:
    Biletomat(SharedMemory<BankState>& state,
            ErrorSender& sender,
            SemaphoreSet& sems,
            MessageQueue& queue,
            MessageQueue& replyQueue,
            Logger& logger,
            int myId,
            SemIndex sem
        ): 
        bankState(state), 
        sender(sender), 
        sems(sems), 
        queue(queue), 
        replyQueue(replyQueue), 
        logger(logger),
        shared(myId, sem)
    {}

    void Start()
    {
        while(true)
        {
            if (!UpdateState())
            {
                break;
            }

            if (shared.evacuation || (shared.closing && shared.qLen == 0))
            {
                break;
            }

            switch(state->Run(sems, logger, queue, replyQueue, bankState))
            {
                case IPCStatus::OK: break;
                case IPCStatus::INTERRUPTED: continue;
                default: return;
            }

            if (!ChangeStateLogic())
            {
                break;
            }
        }
    }

private:
    bool UpdateState()
    {
        SemLockGuard lock(sems, SEM_SHM_MUTEX);

        if (!lock.IsLocked())
        {
            return false;
        }

        shared.qLen = bankState.Data()->biletQueueLen[shared.myId];
        shared.myState = bankState.Data()->biletState[shared.myId];
        shared.evacuation = bankState.Data()->evacuation;
        shared.closing = bankState.Data()->closingTime || !bankState.Data()->bankOpen;

        state = (shared.myState == ( int )BiletomatState::SLEEPING) 
        ? static_cast<BiletState*>(&sleeping) 
        : static_cast<BiletState*>(&open);

        return true;
    }

    bool ChangeStateLogic()
    {
        bool sleeping = false;

        {
            SemLockGuard lock(sems, SEM_SHM_MUTEX);

            if (!lock.IsLocked())
            {
                return false;
            }

            if (shared.myState == ( int )BiletomatState::OPEN &&
                    bankState.Data()->biletState[ shared.myId ]     == ( int )BiletomatState::OPEN &&
                    bankState.Data()->biletState[ 1 - shared.myId ] == ( int )BiletomatState::OPEN &&
                    bankState.Data()->biletQueueLen[ shared.myId ] < bankState.Data()->config.ticketThresholdK
                    ) 
            {
                bankState.Data()->biletState[ shared.myId ] = ( int )BiletomatState::CLOSING;
                shared.myState = ( int )BiletomatState::CLOSING;
            }

            int curLen = bankState.Data()->biletQueueLen[ shared.myId ];

            if (bankState.Data()->biletState[ shared.myId ] == ( int )BiletomatState::CLOSING && curLen == 0)
            {
                bankState.Data()->biletState[ shared.myId ] = ( int )BiletomatState::SLEEPING;
                sleeping = true;
            }
        }

        if (sleeping)
        {
            logger.Log(LogRole::BILETOMAT, "Biletomat uśpiony");
        }

        return true;
    }

private:
    SharedMemory<BankState>& bankState;
    ErrorSender& sender;
    SemaphoreSet& sems;
    MessageQueue& queue;
    MessageQueue& replyQueue;
    Logger& logger;

    BiletSharedState shared;

    BiletomatOpen open{&shared};
    BiletomatSleeping sleeping{&shared};

    BiletState* state = &sleeping;
};
