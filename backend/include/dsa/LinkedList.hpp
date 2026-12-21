#pragma once
// =============================================================================
//  LinkedList<T> - custom singly linked list
//
//  Used in the application for:
//    * Emergency history (IDs of completed / cancelled emergencies, newest
//      first) - EmergencyManager::history_
//    * Dispatch records (master store, chronological order) - DispatchManager
//    * Adjacency lists of the city road graph - dsa::Graph
//
//  Complexity: insertFront O(1), insertBack O(1) (tail pointer),
//              search / remove / update O(n), traversal O(n).
// =============================================================================
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

template <typename T>
class LinkedList {
    struct Node {
        T data;
        Node* next;
        explicit Node(T value) : data(std::move(value)), next(nullptr) {}
    };

    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;

public:
    LinkedList() = default;
    ~LinkedList() { clear(); }

    // Deep copy
    LinkedList(const LinkedList& other) {
        for (Node* n = other.head_; n; n = n->next) insertBack(n->data);
    }
    LinkedList& operator=(const LinkedList& other) {
        if (this != &other) {
            LinkedList tmp(other);
            swap(tmp);
        }
        return *this;
    }
    // Move (steals the node chain)
    LinkedList(LinkedList&& other) noexcept { swap(other); }
    LinkedList& operator=(LinkedList&& other) noexcept {
        if (this != &other) {
            clear();
            swap(other);
        }
        return *this;
    }

    void swap(LinkedList& other) noexcept {
        std::swap(head_, other.head_);
        std::swap(tail_, other.tail_);
        std::swap(size_, other.size_);
    }

    // ---- insertion ---------------------------------------------------------
    void insertFront(T value) {
        Node* n = new Node(std::move(value));
        n->next = head_;
        head_ = n;
        if (!tail_) tail_ = n;
        ++size_;
    }

    void insertBack(T value) {
        Node* n = new Node(std::move(value));
        if (tail_) tail_->next = n;
        else head_ = n;
        tail_ = n;
        ++size_;
    }

    // ---- search ------------------------------------------------------------
    // Returns a pointer to the first element matching pred, or nullptr.
    template <typename Pred>
    T* find(Pred pred) {
        for (Node* n = head_; n; n = n->next)
            if (pred(n->data)) return &n->data;
        return nullptr;
    }
    template <typename Pred>
    const T* find(Pred pred) const {
        for (Node* n = head_; n; n = n->next)
            if (pred(n->data)) return &n->data;
        return nullptr;
    }

    bool contains(const T& value) const {
        return find([&](const T& v) { return v == value; }) != nullptr;
    }

    // ---- update ------------------------------------------------------------
    // Applies fn to the first matching element. Returns true when updated.
    template <typename Pred, typename Fn>
    bool update(Pred pred, Fn fn) {
        if (T* item = find(pred)) {
            fn(*item);
            return true;
        }
        return false;
    }

    // ---- deletion ----------------------------------------------------------
    // Removes the first element matching pred. Returns true if removed.
    template <typename Pred>
    bool removeFirst(Pred pred) {
        Node* prev = nullptr;
        for (Node* cur = head_; cur; prev = cur, cur = cur->next) {
            if (!pred(cur->data)) continue;
            if (prev) prev->next = cur->next;
            else head_ = cur->next;
            if (cur == tail_) tail_ = prev;
            delete cur;
            --size_;
            return true;
        }
        return false;
    }

    bool remove(const T& value) {
        return removeFirst([&](const T& v) { return v == value; });
    }

    T popFront() {
        if (!head_) throw std::out_of_range("LinkedList::popFront on empty list");
        Node* n = head_;
        T value = std::move(n->data);
        head_ = n->next;
        if (!head_) tail_ = nullptr;
        delete n;
        --size_;
        return value;
    }

    // Iterative clear (no recursion, safe for very long lists)
    void clear() noexcept {
        Node* cur = head_;
        while (cur) {
            Node* next = cur->next;
            delete cur;
            cur = next;
        }
        head_ = tail_ = nullptr;
        size_ = 0;
    }

    // ---- traversal ---------------------------------------------------------
    template <typename Fn>
    void forEach(Fn fn) const {
        for (Node* n = head_; n; n = n->next) fn(n->data);
    }
    template <typename Fn>
    void forEachMutable(Fn fn) {
        for (Node* n = head_; n; n = n->next) fn(n->data);
    }

    std::vector<T> toVector() const {
        std::vector<T> out;
        out.reserve(size_);
        for (Node* n = head_; n; n = n->next) out.push_back(n->data);
        return out;
    }

    const T& front() const {
        if (!head_) throw std::out_of_range("LinkedList::front on empty list");
        return head_->data;
    }
    const T& back() const {
        if (!tail_) throw std::out_of_range("LinkedList::back on empty list");
        return tail_->data;
    }

    std::size_t size() const noexcept { return size_; }
    bool isEmpty() const noexcept { return size_ == 0; }
};

}  // namespace dsa
