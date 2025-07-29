#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>

int main(int argc, const char* argv[]) {

    if (argc < 2) {
        printf("Too few arguments <replicator?>\n");
        return -1;
    }

    char buf[64];

    if (argv[1] == "false") {
        int fd = open("/projects/I20240002/andrelucena/test.txt", O_RDONLY);
        read(fd, buf, 64);
        printf("Base read: %s", buf);
    } else {
        sleep(10);
        int fd = open("/projects/I20240002/andrelucena/test.txt", O_RDONLY);
        read(fd, buf, 64);
        printf("Replicator read from peer: %s", buf);
        read(fd, buf, 64);
        printf("Replicator read from NLS: %s", buf);
    }
}