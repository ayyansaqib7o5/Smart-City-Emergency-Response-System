#pragma once
// =============================================================================
//  CircularQueue<T> - fixed-capacity ring buffer
//
//  Used in the application for:
//    * Round-robin rotation of response units of each vehicle type
//      (DispatchManager). When several suitable vehicles are equally close to
//      an emergency, the rotation decides which one is recommended, so work is
//      shared fairly instead of always picking the same unit.
//    * The "next unit for inspection" rotation shown in Vehicle Management.
//
//  front_ and rear_ wrap around with modulo arithmetic, so dequeue + enqueue
//  never shifts elements. Complexity: all operations O(1).
// =============================================================================
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

template <typename T>
class CircularQueue {
    std::vector<T> buffer_;   // fixed-size storage
    std::size_t capacity_;
    std::size_t front_ = 0;   // index of the first element
    std::size_t count_ = 0;   // number of stored elements

public:
    explicit CircularQueue(std::size_t capacity = 16)
        : buffer_(capacity == 0 ? 1 : capacity), capacity_(capacity == 0 ? 1 : capacity) {}

    bool isEmpty() const noexcept { return count_ == 0; }
    bool isFull() const noexcept { return count_ == capacity_; }
    std::size_t size() const noexcept { return count_; }
    std::size_t capacity() const noexcept { return capacity_; }

    // Returns false (instead of throwing) when the queue is full.
    bool enqueue(T value) {
        if (isFull()) return false;
        std::size_t rearIndex = (front_ + count_) % capacity_;
        buffer_[rearIndex] = std::move(value);
        ++count_;
        return true;
    }

    T dequeue() {
        if (isEmpty()) throw std::out_of_range("CircularQueue::dequeue on empty queue");
        T value = std::move(buffer_[front_]);
        front_ = (front_ + 1) % capacity_;
        --count_;
        return value;
    }

    const T& front() const {
        if (isEmpty()) throw std::out_of_range("CircularQueue::front on empty queue");
        return buffer_[front_];
    }

    const T& rear() const {
        if (isEmpty()) throw std::out_of_range("CircularQueue::rear on empty queue");
        return buffer_[(front_ + count_ - 1) % capacity_];
    }

    // Moves the front element to the rear (one round-robin step) and returns it.
    const T& rotate() {
        if (isEmpty()) throw std::out_of_range("CircularQueue::rotate on empty queue");
        T value = dequeue();
        enqueue(std::move(value));
        return rear();
    }

    void clear() noexcept {
        front_ = 0;
        count_ = 0;
    }

    // Elements in queue order (front -> rear).
    std::vector<T> toVector() const {
        std::vector<T> out;
        out.reserve(count_);
        for (std::size_t i = 0; i < count_; ++i) out.push_back(buffer_[(front_ + i) % capacity_]);
        return out;
    }

    std::size_t frontIndex() const noexcept { return front_; }
    std::size_t rearIndex() const noexcept {
        return count_ == 0 ? front_ : (front_ + count_ - 1) % capacity_;
    }
};

}  // namespace dsa
