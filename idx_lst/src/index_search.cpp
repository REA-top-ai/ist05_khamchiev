#include "cli.hpp"
#include "index.hpp"

int main(int argc, char** argv) {
    return run([&] {
        if (argc != 4) throw std::invalid_argument("Usage: index_search LIST INDEX INTEGER");
        const int value = integer(argv[3]);
        List list(argv[1]);
        Index index(argv[2], &list);
        const auto* found = index.search(value);
        if (found->values.empty()) { std::cout << "Empty list\n"; return; }
        std::cout << (found->exact ? "Exact:" : "Nearest:");
        for (int number : found->values) std::cout << ' ' << number;
        std::cout << '\n';
    });
}
