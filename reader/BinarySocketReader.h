#pragma once

#include "Endpoint.h"
#include "UniqueFd.h"
#include "reader/Reader.h"

#include <arpa/inet.h>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <span>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <system_error>
#include <unistd.h>

namespace ll {

// Reads length-prefixed ITCH frames from a TCP socket. Each complete frame goes to the handler
// through deliver() (see Reader.h).
template <typename Handler>
class BinarySocketReader {
public:
    BinarySocketReader(const std::string& path, Handler& handler)
        : fd_(connectTo(path)), handler_(handler) {}

    BinarySocketReader(const BinarySocketReader&) = delete;
    BinarySocketReader& operator=(const BinarySocketReader&) = delete;

    // Reads one buffer's worth and delivers every complete frame in it.
    // Returns false once the file is exhausted.
    bool poll() {
        if (closed_) return false;

        // move any partial message to the front
        std::memmove(buf_.data(), buf_.data() + head_, tail_ - head_);
        tail_ -= head_;
        head_ = 0;

        const ssize_t n = recv(fd_.get(), buf_.data() + tail_, buf_.size() - tail_, MSG_DONTWAIT);
        if (n > 0) {
            tail_ += static_cast<std::size_t>(n);
        } else if (n == 0) {
            closed_ = true;
        } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            throw std::system_error(errno, std::generic_category(), "recv");
        }

        while (tail_ - head_ >= 2) {
            const auto len = static_cast<std::size_t>((std::to_integer<unsigned>(buf_[head_]) << 8) |
                                                      std::to_integer<unsigned>(buf_[head_ + 1]));
            if (tail_ - head_ < 2 + len) {
                break; // partial message
            }
            const std::byte* msg = buf_.data() + head_ + 2;
            deliver(handler_, msg, len, {msg + len, buf_.data() + tail_});
            head_ += 2 + len;
        }

        return !closed_;
    }

private:
    static UniqueFd connectTo(std::string_view path) {

        const auto [host, port] = parseEndpoint(path);

        UniqueFd fd(socket(AF_INET, SOCK_STREAM, 0));
        if (!fd) throw std::system_error(errno, std::generic_category(), "socket");

        sockaddr_in serverAddr{};
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        if (inet_pton(AF_INET, host.c_str(), &serverAddr.sin_addr) != 1) {
            throw std::invalid_argument("bad IPv4 address");
        }
        if (connect(fd.get(), reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) < 0) {
            throw std::system_error(errno, std::generic_category(), "connect " + host);
        }
        return fd;
    }

    UniqueFd fd_;
    Handler& handler_;
    std::array<std::byte, 6 * 1024> buf_{};
    std::size_t head_ = 0;
    std::size_t tail_ = 0;
    bool closed_ = false;
};

} // namespace ll::itch50
