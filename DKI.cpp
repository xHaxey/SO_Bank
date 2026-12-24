#include "ProcessUtils.h"
#include "ErrorSender.h"
#include "SharedMemory.h"
#include "BankIPC.h"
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

    std::cout << "Jestem DKI: PID: " << getpid() << std::endl;

    sender.Send(MakeError("Test error from DKI!", "TEST", 1, 0));

    std::cout << "DKI: Max in building: " << state.Data()->config.maxInBuilding << std::endl;

    return 0;
}