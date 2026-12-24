#include "Globals.h"
#include "ErrorHandler.h"
#include "CLI.h"
#include "SharedMemory.h"
#include "MessageQueue.h"
#include "SemaphoreSet.h"
#include "BankIPC.h"
#include <array>
#include <memory>
#include <cerrno>
#include <csignal>
#include <cstdio>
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
void SpawnProcs(ErrorSender& sender, int msgid, int shmid);
void WaitForChildren(ErrorSender& sender);
void TerminateProcs(ErrorSender& sender);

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
    // Inicjalizacja wysyłacza błędów
    ErrorSender sender(handler.GetQueueId());
    // Inicjalizacja managera wątków
    ThreadManager manager(sender);

    // Initialize Shared Memory
    SharedMemory<BankState> bankState{&sender};

    if (!bankState.IsValid())
    {
        return 1;
    }

    bankState.Data()->config = config;
    
    // Initialize all Semaphore Sets And Message Queues 
    SemaphoreSet semaphores({1, (unsigned short)bankState.Data()->config.maxInBuilding, 1, 0, 0}, &sender);
    std::array<std::unique_ptr<MessageQueue>, NUM_B> biletQueues;
    std::array<std::unique_ptr<MessageQueue>, (int)StationType::COUNT> stationQueues;
    MessageQueue biletReplyQueue(&sender);
    MessageQueue serviceReplyQueue(&sender);
    
    // Load Everything to Shared Memory
    if (!LoadSHM(bankState, semaphores, biletQueues, stationQueues, biletReplyQueue, serviceReplyQueue, sender))
    {
       return 1;
    }

    std::cout << "Jestem Dyrektor: PID: " << getpid() << std::endl;

    SpawnProcs(sender, handler.GetQueueId(), bankState.GetId());

    // Rozpoczęcie odbierania błędów
    handler.Start(manager);

    WaitForChildren(sender);

    handler.Stop();

    manager.JoinAll();

    handler.PrintErrors();

    std::cout << "KONIEC" << std::endl;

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
    state.Data()->activeWorkers[1,2,3,4] = 1;

    state.Data()->biletState[0] = (int)BiletomatState::OPEN;
    state.Data()->biletState[1] = (int)BiletomatState::SLEEPING;

    return true;
}

void SpawnProcs(ErrorSender& sender, int msgid, int shmid)
{
    std::string queueId = std::to_string(msgid);
    std::string stateId = std::to_string(shmid);

    for (const auto& proc : GetStaffProcesses())
    {
        for (int i = 0; i < proc.num; ++i)
        {
            pid_t pid = fork();
            switch (pid)
            {
                case 0:
                {
                    execl(proc.path.c_str(), proc.name.c_str(), queueId.c_str(), stateId.c_str(), static_cast<char*>(nullptr));

                    int saved_errno = errno;

                    ErrorData data{};
                    snprintf(data.msg, sizeof(data.msg), "Failed to execute process: %s", proc.name.c_str());
                    snprintf(data.type, sizeof(data.type), "PROCESS");
                    data.errno_code = saved_errno;
                    data.severity = 3;
                    data.pid = getpid();

                    sender.Send(data);

                    _exit(127);
                }
                case -1:
                {
                    int saved_errno = errno;

                    ErrorData data{};
                    snprintf(data.msg, sizeof(data.msg), "Failed to fork process: %s", proc.name.c_str());
                    snprintf(data.type, sizeof(data.type), "PROCESS");
                    data.errno_code = saved_errno;
                    data.severity = 3;
                    data.pid = getpid();

                    sender.Send(data);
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
            int saved_errno = errno;

            ErrorData data{};
            snprintf(data.msg, sizeof(data.msg), "Failed while waiting for child processes");
            snprintf(data.type, sizeof(data.type), "PROCESS");
            data.errno_code = saved_errno;
            data.severity = 2;
            data.pid = getpid();

            sender.Send(data);
        }

        break;
    }
}

void TerminateProcs(ErrorSender& sender)
{
    for (const auto& cat : live_procs)
    {
        for (pid_t pid : cat.second)
        {
            if (kill(pid, SIGTERM) == -1 && errno != ESRCH)
            {
                int saved_errno = errno;

                ErrorData data{};
                snprintf(data.msg, sizeof(data.msg), "Failed to send SIGTERM to %s (PID %ld)",
                    cat.first.c_str(), static_cast<long>(pid));
                snprintf(data.type, sizeof(data.type), "SIGNAL");
                data.errno_code = saved_errno;
                data.severity = 2;
                data.pid = getpid();

                sender.Send(data);
            }
        }
    }
}
