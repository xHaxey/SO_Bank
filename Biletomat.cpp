#include "ProcessUtils.h"
#include "ErrorSender.h"
#include "SharedMemory.h"
#include "BankIPC.h"
#include <unistd.h>
#include <iostream>

int main(int argc, char* argv[])
{
    if (argc < 3)
    {
        return 1;
    }

    int msgid;
    int shmid;
    if (!ParseInt(argv[1], msgid))
    {
        FallbackError(MakeError("Nie poprawny id kolejki błędów!", "PARSE", 3, 0));
        return 1;
    }

    if (!ParseInt(argv[2], shmid))
    {
        FallbackError(MakeError("Nie poprawny id pamięci wspóldzielonej!", "PARSE", 3, 0));
        return 1;
    }
    ErrorSender sender(msgid);

    SharedMemory<BankState> state(shmid, &sender);

    if (!state.IsValid())
    {
        return 1;
    }

    std::cout << "Jestem Biletomat: PID: " << getpid() << std::endl;

    sender.Send(MakeError("Test error from Biletomat!", "TEST", 1, 0));

    std::cout << "Max in building: " << state.Data()->config.maxInBuilding << std::endl;

    return 0;
}