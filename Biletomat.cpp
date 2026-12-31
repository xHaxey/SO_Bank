#include "ProcessUtils.h"
#include "ErrorSender.h"
#include "SharedMemory.h"
#include "SemaphoreSet.h"
#include "Logger.h"
#include "BankIPC.h"
#include "Biletomat.h"
#include <csignal>

int main(int argc, char* argv[])
{
    // PRZYGOTOWANIE BILETOMATU
    SemIndex SEMAFOR = SEM_COUNT;
    int myId = 0;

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
    else 
    {
        FallbackError(MakeError("Nie poprawny index Biletomatu!", "PARSE", 3, 0));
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

    Biletomat biletomat(state, sender, sems, queue, replyQueue, logger, myId, SEMAFOR);

    struct sigaction sa{};
    sa.sa_handler = [](int) {};
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGUSR2, &sa, nullptr);

    // PRACA BILETOMATU

    biletomat.Start();

    logger.Log(LogRole::BILETOMAT, "Kończę pracę!");

    return 0;
}