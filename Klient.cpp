#include "ProcessUtils.h"
#include "ErrorSender.h"
#include "SharedMemory.h"
#include "SemaphoreSet.h"
#include "Logger.h"
#include "BankIPC.h"
#include "Klient.h"

int main(int argc, char* argv[])
{
    // PRZYGOTOWANIE Klienta

    if (argc < 2)
    {
        return 1;
    }

    int shmid;
    if (!ParseInt(argv[1], shmid))
    {
        FallbackError(MakeError("Nie poprawny id pamięci wspóldzielonej!", "PARSE", 3, 0));
        return 1;
    }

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

    MessageQueue biletQueue_1(state.Data()->biletQueueId[0], &sender);

    if (!biletQueue_1.IsValid())
    {
        return 1;
    }

    MessageQueue biletQueue_2(state.Data()->biletQueueId[1], &sender);

    if (!biletQueue_2.IsValid())
    {
        return 1;
    }

    MessageQueue* biletQueues[2] = { &biletQueue_1, &biletQueue_2 };

    MessageQueue biletReplyQueue(state.Data()->biletReplyQueueId, &sender);

    if (!biletReplyQueue.IsValid())
    {
        return 1;
    }

    Logger logger(sems, state.Data(), &sender);
    if (!logger.IsValid())
    {
        return 1;
    }

    Klient klient(state, sender, sems, logger, biletQueues, biletReplyQueue);


    // PRACA KLIENTA

    if (!klient.EnterBuilding())
    {
        klient.Log("Wracam do domu.");
        return 0;
    } 

    if (!klient.GoToBiletomat())
    {

    }

    return 0;
}
