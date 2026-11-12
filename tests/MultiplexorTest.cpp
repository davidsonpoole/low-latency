#include <cassert>
#include <iostream>

#include "mux/Multiplexor.h"

namespace {

struct CountingSource {
    int remaining;
    int polls = 0;

    bool poll() {
        polls++;
        return --remaining > 0;
    }
};

} // namespace

int main() {
    CountingSource shortSource{2};
    CountingSource longSource{5};

    ll::Multiplexor mux(shortSource, longSource);
    mux.run();

    // run() returns once every source is finished, and keeps polling until the last one is.
    assert(longSource.polls == 5);
    assert(shortSource.polls == 5);
    std::cout << "MultiplexorTest passed\n";
}
