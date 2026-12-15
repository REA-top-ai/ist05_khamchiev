#include "list.hpp"
#include "binary.hpp"
#include <bit>
#include <limits>
#include <stdexcept>

List::List() : owner_(this) {}
List::List(List* owner, int number) : owner_(owner), value(number) {}
List::List(const char* path) : List() {
    for (auto word : binary::read(path, "LST1"))
        add(std::bit_cast<std::int32_t>(word));
}
List::~List() {
    if (owner_ == this) {
        while (head) remove(head);
    }
}
void List::add(int number) {
    List& list = *owner_;
    if (list.count_ == std::numeric_limits<int>::max()) throw std::length_error("List is full.");
    List* node = new List(&list, number);
    node->previous = list.tail;
    if (list.tail) list.tail->next = node;
    else list.head = node;
    list.tail = node;
    ++list.count_;
}
void List::remove(List* node) {
    List& list = *owner_;
    if (!node || node == &list || node->owner_ != &list)
        throw std::invalid_argument("Node does not belong to list.");
    if (node->previous) node->previous->next = node->next;
    else list.head = node->next;
    if (node->next) node->next->previous = node->previous;
    else list.tail = node->previous;
    --list.count_;
    delete node;
}
int List::size() const { return static_cast<int>(owner_->count_); }
void List::serialize(const char* path) const {
    std::vector<std::uint32_t> words;
    words.reserve(size());
    for (auto* p = owner_->head; p; p = p->next) words.push_back(static_cast<std::uint32_t>(p->value));
    binary::write(path, "LST1", words);
}
