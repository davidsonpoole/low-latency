#pragma once

#include <cstdint>

// Capacity of the parser's OrderPool (max simultaneously live orders).
constexpr uint32_t ORDERPOOL = 4L * 1024 * 1024;
