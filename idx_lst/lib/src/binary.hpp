#pragma once
#include <cstdint>
#include <vector>

namespace binary {
std::vector<std::uint32_t> read(const char* path, const char (&magic)[5]);
void write(const char* path, const char (&magic)[5], const std::vector<std::uint32_t>& words);
}
