#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string>
#include <string.h>

using namespace std;

int main(int argc, const char* argv[]) {

    if (argc < 2) {
        printf("Too few arguments <replicator?>\n");
        return -1;
    }

    string file = string("/projects/I20240002/andrelucena/tests/test.txt");
    string message = string("Teste carlos para de me dar fucking gaslight.");
    char buf[message.length()];

    int fd = open(file.c_str(), O_CREAT | O_RDWR | O_TRUNC, 0666);
    sleep(5);

    if (std::string(argv[1]) == std::string("false")) {
        pwrite(fd, message.c_str(), message.length(), 0);
        pread(fd, buf, message.length(), 0);
        printf("Base read: %s\n", buf);
        while(1) {}
        close(fd);
    } else {
        sleep(10);
        pread(fd, buf, message.length(), 0);
        printf("Replicator read from peer: %s\n", buf);
        sleep(10);
        pread(fd, buf, message.length(), 0);
        printf("Replicator read from NLS: %s\n", buf);
        close(fd);
    }
}