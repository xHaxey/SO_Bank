#include "ErrorSender.h"
#include "ProcessUtils.h"
#include "BankIPC.h"
#include "SharedMemory.h"
#include "SemaphoreSet.h"
#include "Logger.h"
#include <unistd.h>
#include <iostream>

int main(int argc, char* argv[]) 
{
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

    SemaphoreSet semaphores(state.Data()->semId, &sender);
    if (!semaphores.IsValid())
    {
        return 1;
    }

    Logger logger(semaphores, state.Data(), &sender);
    if (!logger.IsValid())
    {
        return 1;
    }

    logger.Log(LogRole::KASJER, "Stanowisko gotowe do pracy");

    sender.Send(MakeError("Test error from Kasjer!", "TEST", 2, 0));

    return 0;
}