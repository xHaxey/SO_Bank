#include "Globals.h"
#include "ErrorHandler.h"
#include <unistd.h>
#include <iostream>
#include <string>
#include <sys/wait.h>
#include <map>
#include <vector>

void SpawnProcs();
void TerminateProcs();

ErrorHandler error_handler;

static std::map<std::string, std::vector<int>> live_procs;

int main() 
{
    std::cout << "Jestem Dyrektor: PID: " << getpid() << std::endl;

    SpawnProcs();
    
    if (error_handler.HasErrors())
    {
        // kill all subprocesses, print errors and exit
        TerminateProcs();
        error_handler.PrintErrors();
        exit(1);
    }

    while(wait(NULL) > 0)
    {

    }

    std::cout << "KONIEC" << std::endl;

    return 0;
}

void SpawnProcs()
{
    for (auto& proc : processes)
    {
        for (int i = 0; i < proc->num; i++)
        {
            int pid = 0;
            switch(pid = fork())
            {
                case 0:
                    execl(proc->path.c_str(), proc->name.c_str(), NULL);
                    // TO DO: Handle error here for execl fail
                    exit(1);
                case -1:
                    error_handler.AddErrno("Fork", 0);
                    break;
                default:
                    if (live_procs.find(proc->name) != live_procs.end())
                    {
                        live_procs.at(proc->name).push_back(pid);
                    }
                    else
                    {
                        live_procs.insert(std::pair<std::string, std::vector<int>>(proc->name,{}));
                        live_procs.at(proc->name).push_back(pid);
                    }
                    
                    break;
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