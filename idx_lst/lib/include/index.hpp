#pragma once
#include "list.hpp"
#include <cstddef>
#include <memory>
#include <vector>

struct SearchResult {
    bool exact = false;
    std::vector<int> values;
};

class Index {
    List* list_;
    List* entry_ = nullptr;
    std::unique_ptr<Index> left_owner_, right_owner_;
    SearchResult result_;
    Index(List* list, List* entry);
    void build(const std::vector<List*>& nodes, std::size_t begin, std::size_t end);
    std::vector<List*> ordered() const;
public:
    Index* left = nullptr;
    Index* right = nullptr;
    explicit Index(List* list);
    Index(const char* path, List* list);
    ~Index() = default;
    Index(const Index&) = delete;
    Index& operator=(const Index&) = delete;
    void add(List* entry);
    SearchResult* search(int value);
    void rebalance();
    void serialize(const char* path) const;
};
