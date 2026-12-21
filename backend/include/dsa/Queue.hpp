#pragma once
// =============================================================================
//  Queue<T> - custom FIFO queue built from singly linked nodes
//
//  Used in the application for:
//    * Incoming emergency requests in arrival order (first come, first served
//      view in the Dispatch Center) - DispatchManager::buildQueues()
//    * Breadth-first search over the city road graph - dsa::Graph::bfs()
//
//  Complexity: enqueue / dequeue / front O(1).
// =============================================================================
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

template <typename T>
class Queue {
    struct Node {
        T data;
        Node* next;
        explicit Node(T value) : data(std::move(value)), next(nullptr) {}
    };

    Node* front_ = nullptr;
    Node* rear_ = nullptr;
    std::size_t size_ = 0;

public:
    Queue() = default;
    ~Queue() { clear(); }
    Queue(const Queue& other) {
        for (Node* n = other.front_; n; n = n->next) enqueue(n->data);
    }
    Queue& operator=(const Queue& other) {
        if (this != &other) {
            clear();
            for (Node* n = other.front_; n; n = n->next) enqueue(n->data);
        }
        return *this;
    }
    Queue(Queue&& other) noexcept
        : front_(std::exchange(other.front_, nullptr)),
          rear_(std::exchange(other.rear_, nullptr)),
          size_(std::exchange(other.size_, 0)) {}
    Queue& operator=(Queue&& other) noexcept {
        if (this != &other) {
            clear();
            front_ = std::exchange(other.front_, nullptr);
            rear_ = std::exchange(other.rear_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        return *this;
    }

    void enqueue(T value) {
        Node* n = new Node(std::move(value));
        if (rear_) rear_->next = n;
        else front_ = n;
        rear_ = n;
        ++size_;
    }

    T dequeue() {
        if (!front_) throw std::out_of_range("Queue::dequeue on empty queue");
        Node* n = front_;
        T value = std::move(n->data);
        front_ = n->next;
        if (!front_) rear_ = nullptr;
        delete n;
        --size_;
        return value;
    }

    const T& front() const {
        if (!front_) throw std::out_of_range("Queue::front on empty queue");
        return front_->data;
    }

    bool isEmpty() const noexcept { return size_ == 0; }
    std::size_t size() const noexcept { return size_; }

    void clear() noexcept {
        while (front_) {
            Node* n = front_;
            front_ = n->next;
            delete n;
        }
        rear_ = nullptr;
        size_ = 0;
    }

    std::vector<T> toVector() const {
        std::vector<T> out;
        out.reserve(size_);
        for (Node* n = front_; n; n = n->next) out.push_back(n->data);
        return out;
    }
};

}  // namespace dsa
