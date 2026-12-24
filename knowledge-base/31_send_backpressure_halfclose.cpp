#include <fcntl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

constexpr size_t kOutHighWater = 64 * 1024;

class Connection {
   public:
    explicit Connection(int fd) : fd_(fd) {};

    void enqueue(const std::vector<uint8_t>& data) {
        out_.insert(out_.end(), data.begin(), data.end());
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
            std::cerr << "send loi: " << std::strerror(errno) << "\n";
            closed_ = true;
            return;
        }
        if (out_off_ == out_.size()) {
            out_.clear();
            out_off_ = 0;
        }
    }

    bool want_read() const { return !peer_closed_ && out_.size() < kOutHighWater; }
    bool want_write() const { return out_off_ < out_.size(); }
    bool closed() const { return closed_; }
    size_t pending() const { return out_.size() - out_off_; }
    void mark_peer_closed() { peer_closed_ = true; }

   private:
    int fd_;
    std::vector<uint8_t> out_;
    size_t out_off_ = 0;
    bool peer_closed_ = false;
    bool closed_ = false;
};

int main() {
    int fds[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == -1) {
        std::cerr << "socketpair: " << std::strerror(errno) << "\n";
        return 1;
    }
    int write_fd = fds[0], read_fd = fds[1];

    Connection conn(write_fd);

    std::vector<uint8_t> big(128 * 1024, 'A');  // 128 KiB
    conn.enqueue(big);
    std::cout << "sau enqueue 128 KiB: pending=" << conn.pending()
              << ", want_read=" << conn.want_read() << ", want_write=" << conn.want_write() << "\n";

    conn.flush();
    std::cout << "sau flush 1: pending=" << conn.pending() << ", want_write=" << conn.want_write()
              << "\n";

    uint8_t buf[4096];
    size_t total_read = 0;
    while (conn.pending() > 0) {
        ssize_t r = ::recv(read_fd, buf, sizeof(buf), 0);
        if (r > 0) {
            total_read += static_cast<size_t>(r);
            conn.flush();
        } else if (r == -1 && errno == EAGAIN) {
            conn.flush();
            continue;
        } else
            break;
    }
    std::cout << "đọc được " << total_read << " byte, pending=" << conn.pending() << "\n";

    conn.mark_peer_closed();
    conn.enqueue({1, 2, 3});
    std::cout << "half-close: want_read=" << conn.want_read()
              << ", want_write=" << conn.want_write() << "\n";
    conn.flush();
    std::cout << "sau half-close flush: pending=" << conn.pending() << "\n";

    close(write_fd);
    close(read_fd);
    return 0;
}