#include "Globals.h"
#include "ErrorHandler.h"
#include "CLI.h"
#include "SharedMemory.h"
#include "MessageQueue.h"
#include "SemaphoreSet.h"
#include "BankIPC.h"
#include "Logger.h"
#include <array>
#include <memory>
#include <cerrno>
#include <iostream>
#include <map>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

bool LoadSHM(
    SharedMemory<BankState>& state, 
    SemaphoreSet& semaphores, 
    std::array<std::unique_ptr<MessageQueue>, NUM_B>& biletQueues, 
    std::array<std::unique_ptr<MessageQueue>, (int)StationType::COUNT>& stationQueues, 
    MessageQueue& biletReplyQueue,
    MessageQueue& serviceReplyQueue,
    ErrorSender& sender);
void SpawnProcs(ErrorSender& sender, int shmid);
void WaitForChildren(ErrorSender& sender);

static std::map<std::string, std::vector<pid_t>> live_procs;

int main(int argc, char** argv)
{
    BankConfig config;

    // Parsowanie argumentów
    CLI cli(argc, argv, &config);

    if (!cli.ParseArgs())
    {
        if (!cli.errors.empty())
        {
            for (const auto& error : cli.errors)
            {
                std::cerr << error << std::endl;
            }

            return 1;
        }

        return 0;
    }

    // Inicjalizacja kolejki błędów
    ErrorHandler handler;

    if (!handler.IsValid())
    {
        return 1;
    }

    // Inicjalizacja wysyłacza błędów
    ErrorSender sender(handler.GetQueueId());

    if (!sender.IsValid())
    {
        return 1;
    }

    // Inicjalizacja managera wątków
    ThreadManager manager(sender);

    // Rozpoczęcie odbierania błędów
    handler.Start(manager);

    // Initialize Shared Memory
    SharedMemory<BankState> bankState{&sender};

    if (!bankState.IsValid())
    {
        handler.Stop();

        manager.JoinAll();

        handler.PrintErrors();
        return 1;
    }

    bankState.Data()->config = config;
    bankState.Data()->errorQueueId = handler.GetQueueId();
    
    // Initialize all Semaphore Sets And Message Queues 
    SemaphoreSet semaphores({1, (unsigned short)bankState.Data()->config.maxInBuilding, 1, 0, 0}, &sender);
    std::array<std::unique_ptr<MessageQueue>, NUM_B> biletQueues;
    std::array<std::unique_ptr<MessageQueue>, (int)StationType::COUNT> stationQueues;
    MessageQueue biletReplyQueue(&sender);
    MessageQueue serviceReplyQueue(&sender);
    
    // Load Everything to Shared Memory
    if (!LoadSHM(bankState, semaphores, biletQueues, stationQueues, biletReplyQueue, serviceReplyQueue, sender))
    {
        handler.Stop();

        manager.JoinAll();

        handler.PrintErrors();
        return 1;
    }

    if (!Logger::ResetFiles(&sender))
    {
        handler.Stop();

        manager.JoinAll();

        handler.PrintErrors();
        return 1;
    }

    Logger logger(semaphores, bankState.Data(), &sender);
    if (!logger.IsValid())
    {
        handler.Stop();

        manager.JoinAll();

        handler.PrintErrors();
        return 1;
    }

    logger.Log(LogRole::DYREKTOR, "Start symulacji banku");

    SpawnProcs(sender, bankState.GetId());

    {
        SemLockGuard lock(semaphores, SEM_SHM_MUTEX);

        bankState.Data()->bankOpen = true;
    }

    // TEMP
    for (int i = 0; i < 20; i++)
    {
        std::string bank = std::to_string(bankState.GetId());
        switch(fork())
        {
            case -1: { logger.Log(LogRole::SYSTEM, "Fork się nie powiódł!"); continue; }
            case 0: { execl("./Klient", "Klient", bank.c_str(), static_cast<char*>(nullptr)); _exit(127); }
            default:
            {
            }
        }
    }

    sleep(3);

    {
        SemLockGuard lock(semaphores, SEM_SHM_MUTEX);

        bankState.Data()->bankOpen = false;

        for (auto& cat : live_procs)
        {
            if (cat.first == "Biletomat")
            {
                for (auto& proc : cat.second)
                {
                    kill(proc, SIGUSR2);
                }    
            }
        }
    }

    WaitForChildren(sender);

    handler.Stop();

    manager.JoinAll();

    handler.PrintErrors();

    logger.Log(LogRole::DYREKTOR, "Koniec symulacji banku");

    return 0;
}

bool LoadSHM(
    SharedMemory<BankState>& state, 
    SemaphoreSet& semaphores, 
    std::array<std::unique_ptr<MessageQueue>, NUM_B>& biletQueues, 
    std::array<std::unique_ptr<MessageQueue>, (int)StationType::COUNT>& stationQueues, 
    MessageQueue& biletReplyQueue,
    MessageQueue& serviceReplyQueue,
    ErrorSender& sender)
{    
    if (!semaphores.IsValid())
    {
        return false;
    }

    state.Data()->semId = semaphores.GetId();
    
    for (int i = 0; i < NUM_B; i++)
    {
        biletQueues[i] = std::make_unique<MessageQueue>(&sender);
        if (!biletQueues[i]->IsValid())
        {
            return false;
        }

        state.Data()->biletQueueId[i] = biletQueues[i]->GetId();
    }

    for (int i = 0; i < (int)StationType::COUNT; i++)
    {
        stationQueues[i] = std::make_unique<MessageQueue>(&sender);
        if (!stationQueues[i]->IsValid())
        {
            return false;
        }

        state.Data()->stationQueueId[i] = stationQueues[i]->GetId();
    }

    if (!biletReplyQueue.IsValid())
    {
        return false;
    }

    state.Data()->biletReplyQueueId = biletReplyQueue.GetId();

    if (!serviceReplyQueue.IsValid())
    {
        return false;
    }

    state.Data()->serviceReplyQueueId = serviceReplyQueue.GetId();

    state.Data()->bankOpen = true;
    state.Data()->activeWorkers[0] = NUM_K;

    for (int i = 1; i < NUM_STATIONS; i++)
    {
        state.Data()->activeWorkers[i] = 1;
    }

    state.Data()->remainingLimit[0] = -1;
    state.Data()->remainingLimit[1] = -1;
    state.Data()->remainingLimit[2] = state.Data()->config.limitDKB;
    state.Data()->remainingLimit[3] = state.Data()->config.limitDKZ;
    state.Data()->remainingLimit[4] = state.Data()->config.limitEKH;

    state.Data()->biletState[0] = (int)BiletomatState::OPEN;
    state.Data()->biletState[1] = (int)BiletomatState::SLEEPING;

    return true;
}

void SpawnProcs(ErrorSender& sender, int shmid)
{
    std::string stateId = std::to_string(shmid);

    for (const auto& proc : GetStaffProcesses())
    {
        for (int i = 0; i < proc.num; ++i)
        {
            std::string index = std::to_string(i);
            pid_t pid = fork();
            switch (pid)
            {
                case 0:
                {
                    execl(proc.path.c_str(), proc.name.c_str(), stateId.c_str(), index.c_str(), static_cast<char*>(nullptr));

                    int saved_errno = errno;

                    std::string msg = "Nie udało się wykonać procesu: ";
                    msg += proc.name.c_str();

                    sender.Send(MakeError(msg.c_str(), "PROCESS", 3, saved_errno));

                    _exit(127);
                }
                case -1:
                {
                    int saved_errno = errno;

                    std::string msg = "Nie udało się wykonać fork procesu: ";
                    msg += proc.name.c_str();

                    sender.Send(MakeError(msg.c_str(), "PROCESS", 3, saved_errno));
                    break;
                }
                default:
                {
                    live_procs[proc.name].push_back(pid);
                    break;
                }
            }
        }
    }
}

void WaitForChildren(ErrorSender& sender)
{
    while (true)
    {
        pid_t ended = wait(nullptr);
        if (ended > 0)
        {
            continue;
        }

        if (ended == -1 && errno == EINTR)
        {
            continue;
        }

        if (ended == -1 && errno != ECHILD)
        {
            sender.Send(MakeError("Nie udało się poczekać na procesy potomne!", "PROCESS", 2, errno));
        }

        break;
    }
}