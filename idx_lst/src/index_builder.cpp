#include "cli.hpp"
#include "index.hpp"
#include <filesystem>

int main(int argc, char** argv) {
    return run([&] {
        if (argc != 3) throw std::invalid_argument("Usage: index_builder LIST INDEX");
        List list(argv[1]);
        if (std::filesystem::exists(argv[2]) && std::filesystem::equivalent(argv[1], argv[2]))
            throw std::invalid_argument("List and index must be separate files.");
        Index index(&list);
        index.serialize(argv[2]);
    });
}
