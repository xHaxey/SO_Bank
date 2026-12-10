#include <unistd.h>
#include <iostream>

int main() {
    std::cout << "Jestem Kasjer: PID: " << getpid() << std::endl;
    sleep(10);
    return 0;
}