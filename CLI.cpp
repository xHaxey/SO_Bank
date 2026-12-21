#include "CLI.h"
#include <iostream>
#include <sys/resource.h>
#include <limits.h>
#include <algorithm>
#include <string.h>
#include <cerrno>

CLI::CLI(int argc, char** argv, BankConfig* config) : argc(argc), argv(argv), config(config)
{

}

CLI::~CLI()
{

}

bool CLI::ParseArgs()
{
    for (int i = 1; i < argc; i++)
    {
        std::string arg = argv[i];

        if      (arg == "--n")              ParseIntOption(++i, "--n",  2, 10000, config->maxInBuilding);
        else if (arg == "--l1")             ParseIntOption(++i, "--l1", 0, INT_MAX, config->limitDKB);
        else if (arg == "--l2")             ParseIntOption(++i, "--l2", 0, INT_MAX, config->limitDKZ);
        else if (arg == "--l3")             ParseIntOption(++i, "--l3", 0, INT_MAX, config->limitEKH);
        else if (arg == "--tp")             ParseIntOption(++i, "--tp", 0, 23, config->openHour);
        else if (arg == "--tk")             ParseIntOption(++i, "--tk", 0, 23, config->closeHour);
        else if (arg == "--sec-per-hour")   ParseIntOption(++i, "--sec-per-hour", 1, 60, config->secondsPerHour);
        else if (arg == "--help")           
        { 
            if (argc == 2) { PrintHelp(); return false; }

            errors.push_back("--help nie może być połączone z innymi opcjami!");
            continue;
        }
        else if (arg == "-h")               
        { 
            if (argc == 2) { PrintHelp(); return false; }

            errors.push_back("-h nie może być połączone z innymi opcjami!");
            continue;
        }
        else 
        { 
            std::string err_other = "Nieznana opcja: ";
            err_other += argv[i];
            errors.push_back(err_other); 
            continue; 
        }
    }

    if (!GetProcsLimit()) return false;

    config->ticketThresholdK = (config->maxInBuilding + 1) / 2;
    
    if (!errors.empty()) return false;
    
    return true;
}

void CLI::ParseIntOption(int& index, const char* optionName, int minVal, int maxVal, int& outValue)
{
    if (index >= argc)
    {
        std::string err_string = "Brak wartości dla opcji: ";
        err_string += optionName;
        errors.push_back(err_string);
        return;
    }
    std::string arg = argv[index];

    try
    {
        size_t pos = 0;
        int num = std::stoi(arg, &pos);

        if (pos != arg.size())
        {
            throw 1;
        }

        if (num < minVal || num > maxVal) 
        { 
            std::string err_string = "Opcja: ";
            err_string += optionName;
            err_string += " ogranicza się do przedziału [" + std::to_string(minVal) + "," + std::to_string(maxVal) + "]!";

            errors.push_back(err_string); 
            return; 
        }

        outValue = num;
    }
    catch (...)
    {
        std::string err_string = "Opcja: ";
        err_string += optionName;
        err_string += " przyjmuje tylko liczby!";
        errors.push_back(err_string);
        return;
    }
}

bool CLI::GetProcsLimit()
{
    struct rlimit proc_limit;

    int result = getrlimit(RLIMIT_NPROC, &proc_limit);

    if (result == -1)
    {
        std::string err_string = strerror(errno);
        errors.push_back("Błąd przy getrlimit: " + err_string);
        return false;
    }

    if (proc_limit.rlim_cur == RLIM_INFINITY ||
        proc_limit.rlim_cur == RLIM_SAVED_CUR ||
        proc_limit.rlim_cur == RLIM_SAVED_MAX)
    {
        config->maxConcurrentClients = std::max(config->maxInBuilding * 2, 100);

        return true;
    }

    if (proc_limit.rlim_cur > (rlim_t)INT_MAX)
    {
        config->maxConcurrentClients = INT_MAX - 59;
    }
    else if ((int)proc_limit.rlim_cur < 59)
    {
        errors.push_back("Limit procesów użytkownika jest zbyt mały by bezpiecznie uruchomić symulację!");

        return false;
    }
    else
    {
        config->maxConcurrentClients = (int)proc_limit.rlim_cur - 59;
    }

    if (config->maxInBuilding > config->maxConcurrentClients)
    {
        errors.push_back("Liczba osób w budynku przekracza maksymalną liczbę procesów użytkownika!");
        return false;
    }

    return true;
}

void CLI::PrintHelp()
{
    std::cout   << "Prosta symulacja banku\n"
                << "Użycie: ./Dyrektor   [--n number] [--l1 number] [--l2 number] [--l3 number]\n"
                << "                    [--tp number] [--tk number] [--sec-per-hour number]  \n\n"
                << "Opcje:\n"
                << "    --n Ustawia maksymalną liczbę klientów w budynku\n\n"
                << "    --l1 Ustawia maksymalną liczbę przyjęć dla DKB\n"
                << "    --l2 Ustawia maksymalną liczbę przyjęć dla DKZ\n"
                << "    --l3 Ustawia maksymalną liczbę przyjęć dla EKH\n\n"
                << "    --tp Ustawia godzinę otwarcia banku\n"
                << "    --tk Ustawia godzinę zamknięcia banku\n\n"
                << "    --sec-per-hour Ustawia skalę czasu symulacji według ilości sekund na godzinę\n"
                << std::endl;
}