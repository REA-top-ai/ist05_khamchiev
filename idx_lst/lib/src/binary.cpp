#include "binary.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace fs = std::filesystem;
namespace binary {
namespace {
std::uint32_t read_word(std::istream& in) {
    std::array<unsigned char, 4> bytes{};
    in.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    std::uint32_t value = 0;
    for (unsigned i = 0; i < bytes.size(); ++i)
        value |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
    return value;
}
void write_word(std::ostream& out, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) out.put(static_cast<char>(value >> (8 * i)));
}
}

std::vector<std::uint32_t> read(const char* path, const char (&magic)[5]) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) throw std::runtime_error("Cannot open input file.");
    const auto length = in.tellg();
    in.exceptions(std::ios::failbit | std::ios::badbit);
    in.seekg(0);
    char tag[4];
    in.read(tag, 4);
    if (!std::equal(tag, tag + 4, magic)) throw std::runtime_error("Wrong file type.");
    const auto count = read_word(in);
    if (length != static_cast<std::streamoff>(8 + 4ULL * count))
        throw std::runtime_error("Invalid file length.");
    std::vector<std::uint32_t> words(count);
    for (auto& word : words) word = read_word(in);
    return words;
}

void write(const char* path, const char (&magic)[5], const std::vector<std::uint32_t>& words) {
    if (words.size() > std::numeric_limits<std::uint32_t>::max())
        throw std::length_error("File is too large.");
    const fs::path target(path);
    // Reserve a private staging directory alongside the target for atomic replacement.
    fs::path staging;
    for (unsigned i = 0; ; ++i) {
        staging = target;
        staging += ".tmp-" + std::to_string(i);
        if (fs::create_directory(staging)) break;
    }
    const auto temp = staging / "data";
    try {
        std::ofstream out;
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(temp, std::ios::binary);
        out.write(magic, 4);
        write_word(out, static_cast<std::uint32_t>(words.size()));
        for (auto word : words) write_word(out, word);
        out.close();
        fs::rename(temp, target);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temp, ignored);
        fs::remove(staging, ignored);
        throw;
    }
    fs::remove(staging);
}
}
