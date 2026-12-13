#include "Globals.h"
#include "ErrorHandler.h"
#include <unistd.h>
#include <iostream>
#include <string>
#include <sys/wait.h>
#include <map>
#include <vector>

void SpawnProcs(ErrorSender& sender, int msgid);
void TerminateProcs();

static std::map<std::string, std::vector<int>> live_procs;

int main() 
{
    // Inicjalizacja kolejki błędów 
    ErrorHandler handler;
    // Inicjalizacja wysyłacza błędów
    ErrorSender sender(handler.GetQueueId());
    // Inicjalizacja managera wątków
    ThreadManager manager(sender);

    std::cout << "Jestem Dyrektor: PID: " << getpid() << std::endl;

    SpawnProcs(sender,handler.GetQueueId());

    // Rozpoczęcie odbierania błędów
    handler.Start(manager);

    while(wait(NULL) > 0)
    {

    }

    handler.Stop();

    manager.JoinAll();

    handler.PrintErrors();

    std::cout << "KONIEC" << std::endl;

    return 0;
}

void SpawnProcs(ErrorSender& sender, int msgid)
{
    std::string queueId = std::to_string(msgid);
    
    for (auto& proc : processes)
    {
        for (int i = 0; i < proc->num; i++)
        {
            int pid = 0;
            switch(pid = fork())
            {
                case 0:
                {
                    execl(proc->path.c_str(), proc->name.c_str(), queueId.c_str(), static_cast<char*>(nullptr));

                    int saved_errno = errno;

                    ErrorData data{};

                    snprintf(data.msg, sizeof(data.msg), "Failed to execute process: %s", proc->name.c_str());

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

                    snprintf(data.msg, sizeof(data.msg), "Failed to fork process: %s", proc->name.c_str());

                    snprintf(data.type, sizeof(data.type), "PROCESS");

                    data.errno_code = saved_errno;
                    data.severity = 3;
                    data.pid = getpid();

                    sender.Send(data);
                    break;
                }
                default:
                {
                    live_procs[proc->name].push_back(pid);
                    
                    break;
                }
            }
        }
    }
}

void TerminateProcs()
{
    for (auto& cat : live_procs)
    {
        for (auto& pid : cat.second)
        {
            kill(pid, 15);
        }
    }
}