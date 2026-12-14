#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

#include <cstdint>
#include <iostream>

union Demo {
    int i;
    uint64_t u;
    void* p;
};

int main(void) {
    union Demo d;
    d.i = 42;
    std::cout << "union: d.i = " << d.i << ", sizeof(union) = " << sizeof(Demo)
              << " (không phải 4+8+8)\n";

    int epfd = epoll_create1(0);
    if (epfd == -1) {
        perror("epoll_create1");
        return 1;
    }

    struct epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN;
    ev.data.u64 = 12345;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, 0, &ev) == -1) {
        perror("epoll_ctl");
        return 1;
    }

    std::cout << "Cho go gi do vao stdin...\n";

    struct epoll_event events[8];
    int n = epoll_wait(epfd, events, 8, -1);
    for (int i = 0; i < n; ++i) {
        uint32_t e = events[i].events;
        uint64_t id = events[i].data.u64;
        std::cout << "sự kiện: id = " << id << ", events = 0x" << std::hex << e << std::dec << "\n";
        if (e & EPOLLIN) {
            char buf[256];
            ssize_t r = read(0, buf, sizeof(buf) - 1);
            if (r > 0) {
                buf[r] = '\0';
                std::cout << "  đọc: " << buf;
            } else if (r == 0) {
                std::cout << "  peer đóng (read trả 0)\n";
            }
        }
    }
    close(epfd);
    return 0;
}
