#pragma once

#include <cerrno>
#include <climits>
#include <cstdlib>

inline bool ParseInt(
    const char* arg,
    int& integer
)
{
    if (arg == nullptr)
    {
        return false;
    }

    char* end = nullptr;
    errno = 0;

    long value = std::strtol(arg, &end, 10);

    if (errno == ERANGE ||
        end == arg ||
        *end != '\0' ||
        value < 0 ||
        value > INT_MAX)
    {
        return false;
    }

    integer = static_cast<int>(value);
    return true;
}