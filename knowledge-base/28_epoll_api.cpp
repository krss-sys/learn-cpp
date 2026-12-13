#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>

constexpr int PORT = 8080;
constexpr int MAX_EVENTS = 64;
constexpr size_t MAX_PENDING = 1 << 20;  // 1 MiB: client doc qua cham thi dong

// Du lieu cho gui cua tung client (key = fd)
static std::unordered_map<int, std::string> pending;

// Boc epoll_ctl cho ADD / MOD
static bool set_events(int epfd, int op, int fd, uint32_t events) {
    struct epoll_event ev {};
    ev.events = events;
    ev.data.fd = fd;
    if (epoll_ctl(epfd, op, fd, &ev) == -1) {
        perror("epoll_ctl");
        return false;
    }
    return true;
}

static void close_client(int epfd, int fd) {
    epoll_ctl(epfd, EPOLL_CTL_DEL, fd, nullptr);  
    close(fd);
    pending.erase(fd);
    printf("dong fd %d\n", fd);
}

static bool flush_pending(int fd) {
    std::string &out = pending[fd];
    while (!out.empty()) {
        ssize_t s = send(fd, out.data(), out.size(), MSG_NOSIGNAL);
        if (s > 0) {
            out.erase(0, s);  // send co the chi gui MOT PHAN
        } else if (s == -1 && errno == EINTR) {
            continue;
        } else if (s == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return true;  // buffer day, cho EPOLLOUT
        } else {
            perror("send");
            return false;
        }
    }
    return true;
}

static bool update_interest(int epfd, int fd) {
    uint32_t events = EPOLLIN;
    if (!pending[fd].empty()) events |= EPOLLOUT;
    return set_events(epfd, EPOLL_CTL_MOD, fd, events);
}

static void accept_client(int epfd, int listen_fd) {
    int client = accept4(listen_fd, nullptr, nullptr, SOCK_NONBLOCK);
    if (client == -1) {
        if (errno != EAGAIN && errno != EWOULDBLOCK) perror("accept4");
        return;
    }
    if (!set_events(epfd, EPOLL_CTL_ADD, client, EPOLLIN)) {
        close(client);
        return;
    }
    pending[client] = "";
    printf("client moi: fd %d\n", client);
}

static bool handle_read(int fd) {
    char buf[4096];
    ssize_t r = recv(fd, buf, sizeof(buf), 0);  // LT: doc 1 lan la du
    if (r > 0) {
        pending[fd].append(buf, r);
        if (!flush_pending(fd)) return false;
        return pending[fd].size() <= MAX_PENDING;
    }
    if (r == 0) return false;  // peer dong
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) return true;
    perror("recv");
    return false;
}

static int create_listener() {
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (fd == -1) {
        perror("socket");
        return -1;
    }
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(PORT);

    if (bind(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) == -1 ||
        listen(fd, SOMAXCONN) == -1) {
        perror("bind/listen");
        close(fd);
        return -1;
    }
    return fd;
}

int main() {
    int listen_fd = create_listener();
    if (listen_fd == -1) return 1;

    int epfd = epoll_create1(0);
    if (epfd == -1) {
        perror("epoll_create1");
        return 1;
    }
    if (!set_events(epfd, EPOLL_CTL_ADD, listen_fd, EPOLLIN)) return 1;

    printf("nghe o 127.0.0.1:%d\n", PORT);
    struct epoll_event events[MAX_EVENTS];

    while (true) {
        int n = epoll_wait(epfd, events, MAX_EVENTS, -1);
        if (n == -1) {
            if (errno == EINTR) continue;
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < n; ++i) {
            int fd = events[i].data.fd;
            uint32_t e = events[i].events;

            if (fd == listen_fd) {
                accept_client(epfd, listen_fd);
                continue;
            }

            bool ok = !(e & EPOLLERR);
            // EPOLLHUP cung di qua recv de doc not du lieu con lai
            if (ok && (e & (EPOLLIN | EPOLLHUP))) ok = handle_read(fd);
            if (ok && (e & EPOLLOUT)) ok = flush_pending(fd);
            if (ok) ok = update_interest(epfd, fd);
            if (!ok) close_client(epfd, fd);
        }
    }

    close(epfd);
    close(listen_fd);
    return 0;
}