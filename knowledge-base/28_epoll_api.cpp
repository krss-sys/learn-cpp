#include <stdio.h>
#include <sys/epoll.h>
#include <unistd.h>

#include <cstdint>
#include <iostream>

int main() {
    int epfd = epoll_create1(0);
    if (epfd == -1) {
        perror("epoll_create1");
        return 1;
    }

    struct epoll_event ev;
    ev.events = EPOLLIN;
    ev.data.fd = 0;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, 0, &ev) == -1) {
        perror("epoll_ctl");
        return 1;
    }

    struct epoll_event events[8];
    std::cout << "Cho go gi do vao stdin...\n";
    int n = epoll_wait(epfd, events, 8, -1);
    for (int i = 0; i < n; ++i) {
        int fd = events[i].data.fd;
        uint32_t e = events[i].events;
        printf("fd %d co su kien: 0x%x\n", fd, e);
        if (e & EPOLLIN) {
            printf("    -> co du lieu doc (go gi do)\n");
        }
    }
    close(epfd);
    return 0;
}