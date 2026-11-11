# low-latency — NASDAQ ITCH 5.0 order book benchmark
#
#   make                   release ITCH build -> ./orderbook              (-O2)
#   make all               release build
#   make debug             debug build        -> ./*-debug  (-O0, no inlining)
#   make clean

CXX      ?= c++
CXXSTD   := -std=c++23
WARN     := -Wall -Wextra -Wno-unused-parameter -Wconversion

SHARED_HEADERS := $(wildcard book/*.h collections/*.h)

ITCH_SRC     := itch50/itch50.cpp
ITCH_HEADERS := $(wildcard itch50/*.h) $(SHARED_HEADERS)

# -g costs nothing at runtime and is what makes sample(1) and lldb show
# function names instead of addresses; drop it if you want leaner binaries.
COMMON   := -g -fno-omit-frame-pointer
RELFLAGS := -O2
DBGFLAGS := -O0 -fno-inline

ITCH     := orderbook

.DEFAULT_GOAL := $(ITCH)

# Single translation unit, so compile straight to the binary
# and depend on every header it can see. Switch to -MMD -MP with per-config
# object dirs if it grows into multiple .cpp files.
$(ITCH): $(ITCH_SRC) $(ITCH_HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) $(RELFLAGS) -o $@ $(ITCH_SRC)

$(ITCH)-debug: $(ITCH_SRC) $(ITCH_HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) $(DBGFLAGS) -o $@ $(ITCH_SRC)

.PHONY: all debug clean
all:   $(ITCH)
debug: $(ITCH)-debug

clean:
	$(RM) $(ITCH) $(ITCH)-debug
	$(RM) -r *.dSYM
