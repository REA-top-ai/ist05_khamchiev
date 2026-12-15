#pragma once
#include <charconv>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string_view>

inline int integer(std::string_view text) {
    if (!text.empty() && text.front() == '+' && text.size() > 1 && text[1] >= '0' && text[1] <= '9')
        text.remove_prefix(1);
    int number{};
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, number);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        throw std::invalid_argument("Expected a signed 32-bit integer.");
    return number;
}

template<class Action>
int run(Action action) {
    try { action(); return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
