#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

namespace ll::itch50 {

// Accumulates ITCH messages in the framing the readers expect: a 2-byte big-endian
// length, then the 1-byte message type, then the message body.
class FrameWriter {
public:
    explicit FrameWriter(std::size_t reserveBytes = 64 * 1024) { buf_.reserve(reserveBytes); }

    template <typename Msg>
    void append(char type, const Msg& msg) {
        static_assert(std::is_trivially_copyable_v<Msg>);
        static_assert(1 + sizeof(Msg) <= UINT16_MAX);
        constexpr auto length = static_cast<uint16_t>(1 + sizeof(Msg));

        const std::size_t at = buf_.size();
        buf_.resize(at + 2 + length);
        buf_[at] = static_cast<std::byte>(length >> 8);
        buf_[at + 1] = static_cast<std::byte>(length & 0xFF);
        buf_[at + 2] = static_cast<std::byte>(type);
        std::memcpy(buf_.data() + at + 3, &msg, sizeof(Msg));
    }

    [[nodiscard]] const std::byte* data() const noexcept { return buf_.data(); }
    [[nodiscard]] std::size_t size() const noexcept { return buf_.size(); }
    void clear() noexcept { buf_.clear(); }

private:
    std::vector<std::byte> buf_;
};

} // namespace ll::itch50
