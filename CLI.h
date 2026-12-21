#pragma once
#include "Globals.h"


class CLI
{
public:
    CLI(int argc, char** argv, BankConfig* config);
    ~CLI();

    bool ParseArgs();

private:
    void ParseIntOption(int& index, const char* optionName, int minVal, int maxVal, int& outValue);

    bool GetProcsLimit();

    void PrintHelp();

public:
    std::vector<std::string> errors;

private:
    int argc;
    char** argv = nullptr;
    BankConfig* config = nullptr;
};