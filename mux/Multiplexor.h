#pragma once

#include <concepts>
#include <tuple>

namespace ll {

// A source does a bounded unit of work per poll() and returns false once it is finished.
template <typename S>
concept Pollable = requires(S& source) {
    { source.poll() } -> std::same_as<bool>;
};

// Busy-polls a fixed set of sources until all of them are finished. The set is known
// at compile time, so each poll() is a direct call the compiler can inline.
template <Pollable... Sources>
class Multiplexor {
public:
    explicit Multiplexor(Sources&... sources) : sources_(sources...) {}

    void run() {
        while (pollAll()) {
        }
    }

private:
    bool pollAll() {
        return std::apply(
            [](Sources&... sources) {
                bool active = false;
                ((active = sources.poll() || active), ...);
                return active;
            },
            sources_);
    }

    std::tuple<Sources&...> sources_;
};

} // namespace ll
