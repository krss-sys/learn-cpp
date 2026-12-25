#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <vector>

class Connection {
   private:
    int fd_;
    uint64_t id_;
    std::vector<uint8_t> out_;
    std::size_t out_off_ = 0;
    bool peer_closed_ = false;
    bool closed_ = false;

   public:
    Connection(int fd, uint64_t id) : fd_(fd), id_(id) {}
    ~Connection() {
        if (fd_ > 0) {
            ::close(fd_);
        }
    }

    int fd() const { return fd_; }
    uint64_t id() const { return id_; }
    bool closed() const { return closed_; }
    bool want_read() const { return !peer_closed_ && out_.size() < 64 * 1024; }
    bool want_write() const { return out_off_ < out_.size(); }

    void on_readable() {
        uint8_t buf[4096];
        while (true) {
            ssize_t n = ::recv(fd_, buf, sizeof(buf), 0);
            if (n > 0) {
                std::cout << " [conn " << id_ << "] recv " << n << " byte\n";
                out_.insert(out_.end(), buf, buf + n);
                continue;
            }
            if (n == 0) {
                peer_closed_ = true;
                break;
            }
            if (n == -1 && errno == EAGAIN) break;
            if (n == -1 && errno == EINTR) continue;
            closed_ = true;
            break;
        }
    }

    void flush() {
        while (out_off_ < out_.size()) {
            ssize_t n = ::send(fd_, out_.data() + out_off_, out_.size() - out_off_, MSG_NOSIGNAL);
            if (n > 0) {
                out_off_ += static_cast<std::size_t>(n);
                continue;
            }
            if (n == -1 && errno == EAGAIN) break;
            if (n == -1 && errno == EINTR) continue;
            closed_ = true;
            return;
        }
        if (out_off_ == out_.size()) {
            out_.clear();
            out_off_ = 0;
        }
    }
};

class Epoll {
   public:
    Epoll() : epfd_(epoll_create1(0)) {}
    ~Epoll() {
        if (epfd_ >= 0) ::close(epfd_);
    }
    bool add(int fd, uint32_t events, uint64_t id) {
        struct epoll_event ev{};
        ev.events = events;
        ev.data.u64 = id;
        return epoll_ctl(epfd_, EPOLL_CTL_ADD, fd, &ev) != -1;
    }
    bool mod(int fd, uint32_t events, uint64_t id) {
        struct epoll_event ev{};
        ev.events = events;
        ev.data.u64 = id;
        return epoll_ctl(epfd_, EPOLL_CTL_MOD, fd, &ev) != -1;
    }
    bool del(int fd) { return epoll_ctl(epfd_, EPOLL_CTL_DEL, fd, nullptr) != -1; }
    int wait(std::vector<epoll_event>& out, int timeout_ms) {
        int n = epoll_wait(epfd_, out.data(), static_cast<int>(out.size()), timeout_ms);
        if (n == -1 && errno == EINTR) return 0;
        return n;
    }

   private:
    int epfd_;
};

int main() {
    Epoll ep;
    std::unordered_map<uint64_t, std::unique_ptr<Connection>> conns;
    uint64_t next_id = 1;

    int fds1[2], fds2[2];
    socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds1);
    socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds2);
    int c1 = fds1[0], peer1 = fds1[1];
    int c2 = fds2[0], peer2 = fds2[1];

    uint64_t id1 = next_id++;
    conns.emplace(id1, std::make_unique<Connection>(c1, id1));
    ep.add(c1, EPOLLIN, id1);
    uint64_t id2 = next_id++;
    conns.emplace(id2, std::make_unique<Connection>(c2, id2));
    ep.add(c2, EPOLLIN, id2);
    std::cout << "Đăng ký conn id=" << id1 << " (fd=" << c1 << "), id=" << id2 << " (fd=" << c2
              << ")\n";

    write(peer1, "hello", 5);
    write(peer2, "world", 5);

    std::vector<epoll_event> events(8);
    for (int round = 0; round < 2; ++round) {
        int n = ep.wait(events, 100);
        std::cout << "Lượt " << round << ": " << n << " sự kiện\n";
        for (int i = 0; i < n; ++i) {
            uint32_t ev = events[i].events;
            uint64_t id = events[i].data.u64;
            auto it = conns.find(id);
            if (it == conns.end()) {
                std::cout << "  id=" << id << " không còn → bỏ qua\n";
                continue;
            }
            Connection& conn = *it->second;
            std::cout << "  id=" << id << " ev=0x" << std::hex << ev << std::dec << "\n";
            if (ev & (EPOLLERR | EPOLLHUP)) {
                conns.erase(id);
                continue;
            }
            if (ev & EPOLLIN) conn.on_readable();
            if (ev & EPOLLOUT) conn.flush();
            if (conn.closed()) {
                ep.del(conn.fd());
                conns.erase(id);
            } else {
                uint32_t mask = 0;
                if (conn.want_read()) mask |= EPOLLIN;
                if (conn.want_write()) mask |= EPOLLOUT;
                ep.mod(conn.fd(), mask, id);
            }
        }
    }

    close(peer1);
    close(peer2);
    std::cout << "Xong. conns còn " << conns.size() << " connection\n";
    return 0;
}