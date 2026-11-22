#pragma once

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <system_error>
#include <unistd.h>

#include "reader/Reader.h"
#include "reader/UniqueFd.h"

namespace ll {

// Reads length-prefixed ITCH frames from a file with plain POSIX read(2). Each complete frame
// goes to the handler through deliver() (see Reader.h).
template <typename Handler>
class BinaryFileReader {
public:
    BinaryFileReader(const std::string& path, Handler& handler)
        : file_(::open(path.c_str(), O_RDONLY | O_CLOEXEC)), handler_(handler) {
        if (!file_) {
            throw std::system_error(errno, std::generic_category(), "Could not open ITCH file: " + path);
        }
    }

    BinaryFileReader(const BinaryFileReader&) = delete;
    BinaryFileReader& operator=(const BinaryFileReader&) = delete;

    // Reads one buffer's worth and delivers every complete frame in it.
    // Returns false once the file is exhausted.
    bool poll() {
        if (eof_) {
            return false;
        }

        // move any partial message to the front
        std::memmove(buf_.data(), buf_.data() + head_, tail_ - head_);
        tail_ -= head_;
        head_ = 0;

        const ssize_t n = readSome(buf_.data() + tail_, buf_.size() - tail_);
        if (n == 0) {
            eof_ = true; // read(2) returns 0 only at end of file
            return false;
        }
        tail_ += static_cast<std::size_t>(n);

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

        offset_ += n;
        if (offset_ - dropped_ >= DROP_EVERY) {
            const off_t upTo = offset_ - offset_ % PAGE;   // round down to a page boundary
            static_cast<void>(::posix_fadvise(file_.get(), dropped_, upTo - dropped_, POSIX_FADV_DONTNEED));
            dropped_ = upTo;
        }

        return true;
    }

private:
    // One read(2), retried if a signal interrupts it before any data arrives. May return fewer
    // bytes than asked for; the frame loop copes with that.
    ssize_t readSome(std::byte* dst, std::size_t count) {
        for (;;) {
            const ssize_t n = ::read(file_.get(), dst, count);
            if (n >= 0) {
                return n;
            }
            if (errno != EINTR) {
                throw std::system_error(errno, std::generic_category(), "read ITCH file");
            }
        }
    }

    static constexpr off_t PAGE = 4096;
    static constexpr off_t DROP_EVERY = off_t{32} << 20;   // 32 MB

    UniqueFd file_;
    Handler& handler_;
    std::array<std::byte, 6 * 1024> buf_{};
    std::size_t head_ = 0;
    std::size_t tail_ = 0;
    off_t offset_ = 0;
    off_t dropped_ = 0;
    bool eof_ = false;
};

} // namespace ll
