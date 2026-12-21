#pragma once
// =============================================================================
//  Stack<T> - custom LIFO stack built from singly linked nodes
//
//  Used in the application for:
//    * Recent administrative actions (audit log, newest on top) - AuditManager
//    * Undo of selected reversible operations                   - UndoManager
//    * Iterative tree traversals (BST) and iterative DFS (Graph)
//
//  Complexity: push / pop / peek O(1).
// =============================================================================
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

template <typename T>
class Stack {
    struct Node {
        T data;
        Node* below;
        Node(T value, Node* b) : data(std::move(value)), below(b) {}
    };

    Node* top_ = nullptr;
    std::size_t size_ = 0;

public:
    Stack() = default;
    ~Stack() { clear(); }

    Stack(const Stack& other) {
        // Copy preserving order: collect bottom->top then push.
        std::vector<T> items = other.toVectorBottomUp();
        for (auto& it : items) push(it);
    }
    Stack& operator=(const Stack& other) {
        if (this != &other) {
            Stack tmp(other);
            std::swap(top_, tmp.top_);
            std::swap(size_, tmp.size_);
        }
        return *this;
    }
    Stack(Stack&& other) noexcept
        : top_(std::exchange(other.top_, nullptr)), size_(std::exchange(other.size_, 0)) {}
    Stack& operator=(Stack&& other) noexcept {
        if (this != &other) {
            clear();
            top_ = std::exchange(other.top_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        return *this;
    }

    void push(T value) {
        top_ = new Node(std::move(value), top_);
        ++size_;
    }

    T pop() {
        if (!top_) throw std::out_of_range("Stack::pop on empty stack");
        Node* n = top_;
        T value = std::move(n->data);
        top_ = n->below;
        delete n;
        --size_;
        return value;
    }

    const T& peek() const {
        if (!top_) throw std::out_of_range("Stack::peek on empty stack");
        return top_->data;
    }
    T& peek() {
        if (!top_) throw std::out_of_range("Stack::peek on empty stack");
        return top_->data;
    }

    bool isEmpty() const noexcept { return top_ == nullptr; }
    std::size_t size() const noexcept { return size_; }

    void clear() noexcept {
        while (top_) {
            Node* n = top_;
            top_ = n->below;
            delete n;
        }
        size_ = 0;
    }

    // "Display": items from top (newest) to bottom (oldest).
    std::vector<T> toVector(std::size_t limit = 0) const {
        std::vector<T> out;
        for (Node* n = top_; n; n = n->below) {
            out.push_back(n->data);
            if (limit && out.size() >= limit) break;
        }
        return out;
    }

    std::vector<T> toVectorBottomUp() const {
        std::vector<T> out = toVector();
        for (std::size_t i = 0, j = out.size(); i + 1 < j; ++i, --j)
            std::swap(out[i], out[j - 1]);
        return out;
    }

    // Removes the first element (from the top) matching pred; used when an
    // undo entry becomes invalid. Returns true if removed.
    template <typename Pred>
    bool removeIf(Pred pred) {
        Node* prev = nullptr;
        for (Node* cur = top_; cur; prev = cur, cur = cur->below) {
            if (!pred(cur->data)) continue;
            if (prev) prev->below = cur->below;
            else top_ = cur->below;
            delete cur;
            --size_;
            return true;
        }
        return false;
    }
};

}  // namespace dsa
