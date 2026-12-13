# low-latency — NASDAQ ITCH 5.0 order book benchmark
#
#   make                   release ITCH build -> ./orderbook              (-O2)
#   make itch-generator    release generator  -> ./itch-generator         (-O2)
#   make all               all release builds
#   make debug             all debug builds   -> ./*-debug  (-O0, no inlining)
#   make test              build and run tests/ under ASan and UBSan
#   make clean
#
# The programs share book/, collections/ and itch50/; none depends on another.

CXX      ?= c++
CXXSTD   := -std=c++23
WARN     := -Wall -Wextra -Wno-unused-parameter -Wconversion
INCLUDES := -I.

HEADERS  := $(wildcard */*.h)

ITCH_SRC := itch50/main.cpp
GEN_SRC  := generator/main.cpp

# -g costs nothing at runtime and is what makes sample(1) and lldb show
# function names instead of addresses; drop it if you want leaner binaries.
COMMON   := -g -fno-omit-frame-pointer
RELFLAGS := -O2
DBGFLAGS := -O0 -fno-inline
TESTFLAGS := -O1 -fsanitize=address,undefined -fno-sanitize-recover=all

ITCH     := orderbook
GEN      := itch-generator

GTEST := $(shell pkg-config --cflags --libs gtest_main 2>/dev/null)

TEST_SRCS := $(wildcard tests/*.cpp)
TEST_BINS := $(TEST_SRCS:tests/%.cpp=build/tests/%)

.DEFAULT_GOAL := $(ITCH)

# Each program is a single translation unit, so compile straight to the binary
# and depend on every header it can see. Switch to -MMD -MP with per-config
# object dirs if either grows into multiple .cpp files.
$(ITCH): $(ITCH_SRC) $(HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(INCLUDES) $(COMMON) $(RELFLAGS) -o $@ $(ITCH_SRC)

$(ITCH)-debug: $(ITCH_SRC) $(HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(INCLUDES) $(COMMON) $(DBGFLAGS) -o $@ $(ITCH_SRC)

$(GEN): $(GEN_SRC) $(HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(INCLUDES) $(COMMON) $(RELFLAGS) -o $@ $(GEN_SRC)

$(GEN)-debug: $(GEN_SRC) $(HEADERS)
	$(CXX) $(CXXSTD) $(WARN) $(INCLUDES) $(COMMON) $(DBGFLAGS) -o $@ $(GEN_SRC)

build/tests/%: tests/%.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXSTD) $(WARN) $(INCLUDES) $(COMMON) $(TESTFLAGS) -o $@ $< $(GTEST)

.PHONY: all debug test clean
all:   $(ITCH) $(GEN)
debug: $(ITCH)-debug $(GEN)-debug

test: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do $$t; done

clean:
	$(RM) $(ITCH) $(ITCH)-debug $(GEN) $(GEN)-debug
	$(RM) -r *.dSYM build
