#pragma once
#include <cstddef>

class List {
    friend class Index;
    List* owner_;
    std::size_t count_ = 0;
    List(List* owner, int number);
public:
    List* head = nullptr;
    List* tail = nullptr;
    List* next = nullptr;
    List* previous = nullptr;
    int value = 0;

    List();
    explicit List(const char* path);
    ~List();
    List(const List&) = delete;
    List& operator=(const List&) = delete;
    void add(int number);
    void remove(List* node);
    int size() const;
    void serialize(const char* path) const;
};
