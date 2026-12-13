//
// Created by Davidson Poole on 12/12/26.
//

#include <gtest/gtest.h>
#include <cstdint>
#include <stdexcept>

#include "allocators/ArenaAllocator.h"

TEST(ArenaAllocator, ExactFitSucceeds) {
    ArenaAllocator arena(64);
    EXPECT_NO_THROW(arena.alloc(64));
}

TEST(ArenaAllocator, ThrowsWhenExhausted) {
    ArenaAllocator arena(64);
    arena.alloc(64);
    EXPECT_THROW(arena.alloc(1), std::out_of_range);
}

TEST(ArenaAllocator, ThrowsOnOversizedRequest) {
    ArenaAllocator arena(64);
    EXPECT_THROW(arena.alloc(65), std::out_of_range);
    EXPECT_THROW(arena.alloc(SIZE_MAX), std::out_of_range);
}

TEST(ArenaAllocator, ResetAllowsReuse) {
    ArenaAllocator arena(64);
    void* a = arena.alloc(64);
    arena.reset();
    EXPECT_EQ(arena.alloc(64), a);
}
