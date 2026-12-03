#include <stdio.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

int main() {
    int fd = open("/dev/my_poll_dev", O_RDONLY);
    struct pollfd fds;

    fds.fd = fd;
    fds.events = POLLIN;

    printf("Ожидание события через poll (каждые 5 сек)...\n");
    while(1) {
        int ret = poll(&fds, 1, -1); // -1 означает бесконечное ожидание
        if (ret > 0 && (fds.revents & POLLIN)) {
            printf("Событие! Драйвер проснулся.\n");
        }
    }
    return 0;
}


