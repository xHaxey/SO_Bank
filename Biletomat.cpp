#include "ProcessUtils.h"
#include "ErrorSender.h"
#include <unistd.h>
#include <iostream>

int main(int argc, char* argv[])
{
    int msgid;
    if (!ParseQueueId(argc, argv, msgid))
    {
        ErrorData data{};

        snprintf(data.msg, sizeof(data.msg), "Invalid error queue ID");

        snprintf(data.type, sizeof(data.type), "PARSE");

        data.errno_code = 0;
        data.severity = 3;
        data.pid = getpid();

        FallbackError(data);
        return 1;
    }

    ErrorSender sender(msgid);
    std::cout << "Jestem Biletomat: PID: " << getpid() << std::endl;

    ErrorData data{};

    snprintf(data.msg, sizeof(data.msg), "Test error from Biletomat");

    snprintf(data.type, sizeof(data.type), "TEST");

    data.errno_code = 0;
    data.severity = 1;
    data.pid = getpid();

    sender.Send(data);


    sleep(10);
    return 0;
}