#include "cli.hpp"
#include "list.hpp"
#include <unordered_set>

int main(int argc, char** argv) {
    return run([&] {
        if (argc != 2) throw std::invalid_argument("Usage: deduplicate_list LIST");
        List list(argv[1]);
        std::unordered_set<int> seen;
        for (auto* p = list.head; p;) {
            auto* next = p->next;
            if (!seen.insert(p->value).second) list.remove(p);
            p = next;
        }
        list.serialize(argv[1]);
    });
}
