#include "cli.hpp"
#include "list.hpp"

int main(int argc, char** argv) {
    return run([&] {
        if (argc < 2) throw std::invalid_argument("Usage: list_builder FILE [INTEGER ...]");
        List list;
        for (int i = 2; i < argc; ++i) list.add(integer(argv[i]));
        list.serialize(argv[1]);
    });
}
