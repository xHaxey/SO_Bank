#include "ProcessUtils.h"
#include "ErrorSender.h"
#include "SharedMemory.h"
#include "SemaphoreSet.h"
#include "Logger.h"
#include "BankIPC.h"
#include <unistd.h>

SemIndex SEMAFOR = SEM_COUNT;
int myId = 0;

TicketReplyMsg ProcessTicket(TicketRequestMsg msg, SharedMemory<BankState>& state, SemaphoreSet& sems);

int main(int argc, char* argv[])
{
    // PRZYGOTOWANIE BILETOMATU

    if (argc < 3)
    {
        return 1;
    }

    int shmid;
    if (!ParseInt(argv[1], shmid))
    {
        FallbackError(MakeError("Nie poprawny id pamięci wspóldzielonej!", "PARSE", 3, 0));
        return 1;
    }

    if (!ParseInt(argv[2], myId))
    {
        FallbackError(MakeError("Nie poprawny index Biletomatu!", "PARSE", 3, 0));
        return 1;
    }

    if (myId == 0) SEMAFOR = SEM_BILETOMAT1_WAKE;
    else if (myId == 1) SEMAFOR = SEM_BILETOMAT2_WAKE;
    else return 1;

    SharedMemory<BankState> state(shmid, nullptr);

    if (!state.IsValid())
    {
        return 1;
    }

    ErrorSender sender(state.Data()->errorQueueId);
    
    if (!sender.IsValid())
    {
        return 1;
    }

    SemaphoreSet sems(state.Data()->semId, &sender);
    if (!sems.IsValid())
    {
        return 1;
    }

    MessageQueue queue(state.Data()->biletQueueId[myId], &sender);
    if (!queue.IsValid())
    {
        return 1;
    }

    MessageQueue replyQueue(state.Data()->biletReplyQueueId, &sender);
    if (!replyQueue.IsValid())
    {
        return 1;
    }

    Logger logger(sems, state.Data(), &sender);
    if (!logger.IsValid())
    {
        return 1;
    }

    // PRACA BILETOMATU

    logger.Log(LogRole::BILETOMAT, "Stanowisko gotowe do pracy");

    while(true)
    {
        bool evacuation = 0;
        bool closing = 0;
        int qLen = 0;
        int myState = 0;

        {
            SemLockGuard lock(sems, SEM_SHM_MUTEX);

            if (!lock.IsLocked())
            {
                break;
            }

            evacuation = state.Data()->evacuation;
            closing = state.Data()->closingTime || !state.Data()->bankOpen;
            qLen = state.Data()->biletQueueLen[myId];
            myState = state.Data()->biletState[myId];

            if (myState == (int)BiletomatState::CLOSING && qLen == 0)
            {
                state.Data()->biletState[myId] = (int)BiletomatState::SLEEPING;
                myState = (int)BiletomatState::SLEEPING;
            }
        }

        if (evacuation)
        {
            break;
        }
        else if (closing && qLen == 0)
        {
            break;
        }
        else if (myState == (int)BiletomatState::SLEEPING)
        {
            IPCStatus status = sems.Pop(SEMAFOR, 1, true);

            if (status == IPCStatus::REMOVED || status == IPCStatus::ERROR)
            {
                break;
            }
            else if (status == IPCStatus::INTERRUPTED)
            {
                continue;
            }

            logger.Log(LogRole::BILETOMAT, "Biletomat wybudzony");
            continue;
        }
        else
        {
            TicketRequestMsg request{};

            IPCStatus status = queue.Pop(request, 0, false, true);

            if (status == IPCStatus::REMOVED || status == IPCStatus::ERROR)
            {
                break;
            }
            if (status == IPCStatus::INTERRUPTED)
            {
                continue;
            }
            
            TicketReplyMsg reply = ProcessTicket(request, state, sems);

            replyQueue.Push(reply);

            int biletId = myId + 1;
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
                logLine += "-> Powód odrzucenia: " + std::to_string(reply.rejectReason);

            }
            logger.Log(LogRole::BILETOMAT, logLine);
            usleep(50000);
        }
    }

    return 0;
}

TicketReplyMsg ProcessTicket(TicketRequestMsg msg, SharedMemory<BankState>& state, SemaphoreSet& sems)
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

    int otherId = 1 - myId;

    if (state.Data()->biletState[myId]    == (int)BiletomatState::OPEN &&
        state.Data()->biletState[otherId] == (int)BiletomatState::OPEN)
    {
        if (state.Data()->biletQueueLen[myId] < state.Data()->config.ticketThresholdK)
        {
            state.Data()->biletState[myId] = (int)BiletomatState::CLOSING;
        }

    }
    
    return msgOut;
}