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

class FrameDecoder {
   private:
    std::vector<uint8_t> buf_;

   public:
    void feed(const uint8_t* data, size_t n) { buf_.insert(buf_.end(), data, data + n); }

    bool next(std::vector<uint8_t>& out) {
        if (buf_.size() < 4) return false;
        uint32_t len = (uint32_t(buf_[0]) << 24) | (uint32_t(buf_[1]) << 16) |
                       (uint32_t(buf_[2]) << 8) | uint32_t(buf_[3]);
        if (buf_.size() < 4 + len) return false;
        out.assign(buf_.begin() + 4, buf_.begin() + 4 + len);
        buf_.erase(buf_.begin(), buf_.begin() + 4 + len);
        return true;
    }

    bool has_error() const { return false; }
};

std::vector<uint8_t> encode_frame(const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> f;
    uint32_t len = payload.size();
    f.push_back(uint8_t(len >> 24));
    f.push_back(uint8_t(len >> 16));
    f.push_back(uint8_t(len >> 8));
    f.push_back(uint8_t(len));
    f.insert(f.end(), payload.begin(), payload.end());
    return f;
}

int main() {
    int fds[2];
    if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == -1) {
        std::cerr << "socketpair: " << std::strerror(errno) << "\n";
        return 1;
    }
    int read_fd = fds[0], write_fd = fds[1];

    auto f1 = encode_frame({1, 2, 3});
    auto f2 = encode_frame({4, 5});
    auto f3 = encode_frame({6, 7, 8, 9});
    write(write_fd, f1.data(), f1.size());
    write(write_fd, f2.data(), f2.size());
    write(write_fd, f3.data(), 2);
    write(write_fd, f3.data() + 2, f3.size() - 2);

    FrameDecoder decoder;
    uint8_t buf[4096];
    int frame_count = 0;
    while (true) {
        ssize_t n = ::recv(read_fd, buf, sizeof(buf), 0);
        if (n > 0) {
            decoder.feed(buf, n);
            std::vector<uint8_t> frame;
            while (decoder.next(frame)) {
                frame_count++;
                std::cout << "frame #" << frame_count << ": len=" << frame.size() << ", payload=[";
                for (auto b : frame) std::cout << int(b) << " ";
                std::cout << "]\n";
            }
            continue;
        } else if (n == 0) {
            std::cout << "peer dong (recv == 0)\n";
            break;
        } else {
            if (errno == EAGAIN) {
                std::cout << "EAGAIN: het du lieu, dung vong lap\n";
                break;
            }
            if (errno == EINTR) continue;
            std::cerr << "recv loi: " << std::strerror(errno) << "\n";
            break;
        }
    }
    std::cout << "Tong frame: " << frame_count << " (mong doi 3)\n";
    close(read_fd);
    close(write_fd);
    return 0;
}