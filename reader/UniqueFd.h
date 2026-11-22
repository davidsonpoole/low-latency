//
// Created by davidson on 11/11/26.
//

#ifndef LOW_LATENCY_UNIQUEFD_H
#define LOW_LATENCY_UNIQUEFD_H
#include <utility>
#include <unistd.h>

namespace ll {

class UniqueFd {
public:
    UniqueFd() = default;
    explicit UniqueFd(const int fd) noexcept : fd_(fd) {}

    ~UniqueFd() { reset(); }

    UniqueFd(const UniqueFd& fd) = delete;
    UniqueFd& operator=(const UniqueFd& fd) = delete;

    UniqueFd(UniqueFd&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    UniqueFd& operator=(UniqueFd&& other) noexcept {
        if (this != &other) {
            reset();
            fd_ = std::exchange(other.fd_, -1);
        }
        return *this;
    }

    [[nodiscard]] int get() const noexcept { return fd_; }
    explicit operator bool() const noexcept { return fd_ >= 0; }

    void reset() noexcept {
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }

    }

private:
    int fd_ = -1;
};

} // namespace ll

#endif // LOW_LATENCY_UNIQUEFD_H
