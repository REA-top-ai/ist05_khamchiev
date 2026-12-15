#include "index.hpp"
#include "binary.hpp"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

Index::Index(List* list, List* entry) : list_(list), entry_(entry) {
    if (!list) throw std::invalid_argument("Missing list.");
}

Index::Index(List* list) : Index(list, nullptr) {
    std::vector<List*> nodes;
    for (auto* p = list->head; p; p = p->next) nodes.push_back(p);
    std::stable_sort(nodes.begin(), nodes.end(), [](auto* a, auto* b) { return a->value < b->value; });
    nodes.erase(std::unique(nodes.begin(), nodes.end(),
        [](auto* a, auto* b) { return a->value == b->value; }), nodes.end());
    build(nodes, 0, nodes.size());
}

Index::Index(const char* path, List* list) : Index(list, nullptr) {
    const auto words = binary::read(path, "IDX1");
    if (words.empty() || words[0] != static_cast<unsigned>(list->size()) || words.size() % 2 != 1)
        throw std::runtime_error("Index does not match the list.");
    std::vector<List*> positions;
    std::unordered_set<int> distinct;
    for (auto* p = list->head; p; p = p->next) {
        positions.push_back(p);
        distinct.insert(p->value);
    }
    std::vector<List*> sorted;
    for (std::size_t i = 1; i < words.size(); i += 2) {
        const auto pos = words[i];
        if (pos >= positions.size()) throw std::runtime_error("Invalid index position.");
        auto* p = positions[pos];
        if (words[i + 1] != static_cast<std::uint32_t>(p->value) ||
            (!sorted.empty() && sorted.back()->value >= p->value))
            throw std::runtime_error("Invalid or outdated index.");
        sorted.push_back(p);
    }
    if (distinct.size() != sorted.size()) throw std::runtime_error("Incomplete index.");
    build(sorted, 0, sorted.size());
}

void Index::build(const std::vector<List*>& nodes, std::size_t begin, std::size_t end) {
    if (begin == end) return;
    const auto middle = begin + (end - begin) / 2;
    entry_ = nodes[middle];
    if (begin < middle) {
        left_owner_.reset(new Index(list_, nullptr));
        left = left_owner_.get();
        left->build(nodes, begin, middle);
    }
    if (middle + 1 < end) {
        right_owner_.reset(new Index(list_, nullptr));
        right = right_owner_.get();
        right->build(nodes, middle + 1, end);
    }
}

std::vector<List*> Index::ordered() const {
    std::vector<List*> nodes;
    std::vector<const Index*> pending;
    const Index* p = entry_ ? this : nullptr;
    while (p || !pending.empty()) {
        while (p) { pending.push_back(p); p = p->left; }
        p = pending.back();
        pending.pop_back();
        nodes.push_back(p->entry_);
        p = p->right;
    }
    return nodes;
}

void Index::add(List* entry) {
    if (!entry || entry == list_ || entry->owner_ != list_)
        throw std::invalid_argument("Index requires a node from its list.");
    Index* node = this;
    while (node->entry_) {
        if (entry->value == node->entry_->value) return;
        const bool smaller = entry->value < node->entry_->value;
        auto& owner = smaller ? node->left_owner_ : node->right_owner_;
        auto& child = smaller ? node->left : node->right;
        if (!owner) {
            owner.reset(new Index(list_, entry));
            child = owner.get();
            return;
        }
        node = child;
    }
    node->entry_ = entry;
}

void Index::rebalance() {
    const auto nodes = ordered();
    Index balanced(list_, nullptr);
    balanced.build(nodes, 0, nodes.size());
    entry_ = balanced.entry_;
    left_owner_.swap(balanced.left_owner_);
    right_owner_.swap(balanced.right_owner_);
    left = left_owner_.get();
    right = right_owner_.get();
}

SearchResult* Index::search(int value) {
    result_ = {};
    std::vector<const Index*> lower, upper;
    for (const Index* p = this; p && p->entry_; ) {
        const int key = p->entry_->value;
        if (key == value) {
            result_.exact = true;
            result_.values.push_back(key);
            return &result_;
        }
        if (key < value) { lower.push_back(p); p = p->right; }
        else { upper.push_back(p); p = p->left; }
    }
    // Advance the predecessor or successor iterator with the smaller distance.
    while (result_.values.size() < 2 && (!lower.empty() || !upper.empty())) {
        const bool take_lower = upper.empty() || (!lower.empty() &&
            static_cast<long long>(value) - lower.back()->entry_->value <=
            static_cast<long long>(upper.back()->entry_->value) - value);
        auto& stack = take_lower ? lower : upper;
        const Index* p = stack.back();
        stack.pop_back();
        result_.values.push_back(p->entry_->value);
        for (p = take_lower ? p->left : p->right; p; p = take_lower ? p->right : p->left)
            stack.push_back(p);
    }
    return &result_;
}

void Index::serialize(const char* path) const {
    std::unordered_map<const List*, std::uint32_t> positions;
    std::uint32_t position = 0;
    for (auto* p = list_->head; p; p = p->next) positions.emplace(p, position++);
    std::vector<std::uint32_t> words{position};
    for (auto* p : ordered()) {
        words.push_back(positions.at(p));
        words.push_back(static_cast<std::uint32_t>(p->value));
    }
    binary::write(path, "IDX1", words);
}
