# low-latency — NASDAQ ITCH 5.0 order book benchmark + matching engine
#
#   make                   release ITCH build -> ./orderbook              (-O2)
#   make matching-engine   release engine     -> ./matching-engine        (-O2)
#   make all               both release builds
#   make debug             both debug builds  -> ./*-debug  (-O0, no inlining)
#   make clean
#
# Both programs share book/ and collections/; neither depends on the other.

CXX      ?= c++
CXXSTD   := -std=c++23
WARN     := -Wall -Wextra -Wno-unused-parameter -Wconversion

SHARED_HEADERS := $(wildcard book/*.h collections/*.h)

ITCH_SRC     := itch50/itch50.cpp
ITCH_HEADERS := $(wildcard itch50/*.h) $(SHARED_HEADERS)

ME_SRC       := matching_engine/main.cpp
ME_HEADERS   := $(wildcard matching_engine/*.h) $(SHARED_HEADERS)

# -g costs nothing at runtime and is what makes sample(1) and lldb show
# function names instead of addresses; drop it if you want leaner binaries.
COMMON   := -g -fno-omit-frame-pointer
RELFLAGS := -O2
DBGFLAGS := -O0 -fno-inline

ITCH     := orderbook
ME       := matching-engine

.DEFAULT_GOAL := $(ITCH)

# Each program is a single translation unit, so compile straight to the binary
# and depend on every header it can see. Switch to -MMD -MP with per-config
# object dirs if either grows into multiple .cpp files.
$(ITCH): $(ITCH_SRC) $(ITCH_HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) $(RELFLAGS) -o $@ $(ITCH_SRC)

$(ITCH)-debug: $(ITCH_SRC) $(ITCH_HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) $(DBGFLAGS) -o $@ $(ITCH_SRC)

$(ME): $(ME_SRC) $(ME_HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) $(RELFLAGS) -o $@ $(ME_SRC)

$(ME)-debug: $(ME_SRC) $(ME_HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(COMMON) $(DBGFLAGS) -o $@ $(ME_SRC)

.PHONY: all debug clean
all:   $(ITCH) $(ME)
debug: $(ITCH)-debug $(ME)-debug

clean:
	$(RM) $(ITCH) $(ITCH)-debug $(ME) $(ME)-debug
	$(RM) -r *.dSYM
