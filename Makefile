# low-latency — NASDAQ ITCH 5.0 order book benchmark
#
#   make          release build -> ./orderbook        (-O2)
#   make debug    debug build   -> ./orderbook-debug  (-O0, no inlining)
#   make clean

CXX      ?= c++
CXXSTD   := -std=c++23
WARN     := -Wall -Wextra -Wno-unused-parameter -Wconversion

SRC      := itch50/itch50.cpp
HEADERS  := $(wildcard itch50/*.h book/*.h collections/*.h)

# -g costs nothing at runtime and is what makes sample(1) and lldb show
# function names instead of addresses; drop it if you want leaner binaries.
COMMON   := -g -fno-omit-frame-pointer

RELEASE  := orderbook
DEBUG    := orderbook-debug

.DEFAULT_GOAL := $(RELEASE)

# Single translation unit, so compile straight to the binary and depend on
# every header. Switch to -MMD -MP with per-config object dirs if this grows
# into multiple .cpp files.
$(RELEASE): $(SRC) $(HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) -O2 -o $@ $(SRC)

$(DEBUG): $(SRC) $(HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) -O0 -fno-inline -o $@ $(SRC)

.PHONY: all debug clean
all:   $(RELEASE)
debug: $(DEBUG)

clean:
	$(RM) $(RELEASE) $(DEBUG)
	$(RM) -r $(RELEASE).dSYM $(DEBUG).dSYM
