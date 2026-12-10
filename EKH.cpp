#include <unistd.h>
#include <iostream>

int main() {
    std::cout << "Jestem EKH: PID: " << getpid() << std::endl;
    sleep(10);
    return 0;
}