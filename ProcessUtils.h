#pragma once

#include <cerrno>
#include <climits>
#include <cstdlib>

inline bool ParseQueueId(
    int argc,
    char* argv[],
    int& msgid
)
{
    if (argc < 2 || argv[1] == nullptr)
        return false;

    char* end = nullptr;
    errno = 0;

    long value = std::strtol(argv[1], &end, 10);

    if (errno == ERANGE ||
        end == argv[1] ||
        *end != '\0' ||
        value < 0 ||
        value > INT_MAX)
    {
        return false;
    }

    msgid = static_cast<int>(value);
    return true;
}