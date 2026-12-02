#pragma once

#include <concepts>
#include <tuple>

namespace ll {

template <typename S>
concept Pollable = requires(S& source) {
    { source.poll() } -> std::same_as<bool>;
};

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
