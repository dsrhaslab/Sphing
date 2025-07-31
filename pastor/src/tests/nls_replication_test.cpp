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
    string file2 = string("/projects/I20240002/andrelucena/tests/test2.txt");
    string message = string("Teste carlos para de me dar fucking gaslight.");
    string message2 = string("Eu preciso mesmo de conseguir chegar ao fundo disto.");
    char buf[message.length()];
    char buf2_half[(message2.length()/2)+1];
    char buf2[message2.length()];

    if (std::string(argv[1]) == std::string("false")) {
        int fd = open(file.c_str(), O_CREAT | O_RDWR | O_TRUNC, 0666);
        int fd2 = open(file2.c_str(), O_CREAT | O_RDWR | O_TRUNC, 0666);
        sleep(10);

        pwrite(fd, message.c_str(), message.length(), 0);
        pwrite(fd2, message2.c_str(), message2.length(), 0);
        pread(fd, buf, message.length(), 0);
        printf("Base read 1: %s\n", buf);
        pread(fd2, buf2_half, message2.length()/2, 0);
        buf2_half[message2.length()/2] = '\0';
        printf("Base half-read 2: %s\n", buf2_half);
        while(1) {}
        close(fd);
        close(fd2);
    } else {
        sleep(5);
        int fd = open(file.c_str(), O_RDONLY, 0666);
        int fd2 = open(file2.c_str(), O_RDONLY, 0666);
        sleep(15);
        pread(fd, buf, message.length(), 0);
        printf("Replicator read 1 from peer: %s\n", buf);
        sleep(10);
        pread(fd, buf, message.length(), 0);
        printf("Replicator read 1 from NLS: %s\n", buf);
        sleep(10);
        pread(fd2, buf2_half, 1, 0);
        buf2_half[1] = '\0';
        printf("Replicator half-read 2 from peer: %s\n", buf2_half);
        sleep(10);
        pread(fd2, buf2, message2.length(), 0);
        printf("Replicator full-read 2 from NLS: %s\n", buf2);
        sleep(10);
        close(fd);
        close(fd2);
    }
}