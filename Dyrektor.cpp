#include "Globals.h"
#include "ErrorHandler.h"
#include "CLI.h"
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <iostream>
#include <map>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

void SpawnProcs(ErrorSender& sender, int msgid);
void WaitForChildren(ErrorSender& sender);
void TerminateProcs(ErrorSender& sender);

static std::map<std::string, std::vector<pid_t>> live_procs;
BankConfig config;

int main(int argc, char** argv)
{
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

    std::cout << "Jestem Dyrektor: PID: " << getpid() << std::endl;

    SpawnProcs(sender, handler.GetQueueId());

    // Rozpoczęcie odbierania błędów
    handler.Start(manager);

    WaitForChildren(sender);

    handler.Stop();

    manager.JoinAll();

    handler.PrintErrors();

    std::cout << "KONIEC" << std::endl;

    return 0;
}

void SpawnProcs(ErrorSender& sender, int msgid)
{
    std::string queueId = std::to_string(msgid);

    for (const auto& proc : GetStaffProcesses())
    {
        for (int i = 0; i < proc.num; ++i)
        {
            pid_t pid = fork();
            switch (pid)
            {
                case 0:
                {
                    execl(proc.path.c_str(), proc.name.c_str(), queueId.c_str(), static_cast<char*>(nullptr));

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
