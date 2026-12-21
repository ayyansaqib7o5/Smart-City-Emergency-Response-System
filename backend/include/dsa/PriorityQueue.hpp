#pragma once
// =============================================================================
//  PriorityQueue<T, Higher> - custom binary heap (array representation)
//
//  Higher(a, b) returns true when a must be served BEFORE b. The element for
//  which no other element is "higher" sits at index 0 (the root).
//
//  Array layout:  parent(i) = (i-1)/2, left(i) = 2i+1, right(i) = 2i+2
//
//  Used in the application for:
//    * Emergency triage: Critical > High > Medium > Low, ties broken by
//      earlier registration time (DispatchManager / EmergencyPriority)
//    * Dijkstra's shortest path (min-distance frontier) - dsa::Graph
//
//  Complexity: insert O(log n), extractTop O(log n), peek O(1),
//              heapify (bottom-up build) O(n).
// =============================================================================
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dsa {

template <typename T, typename Higher = std::greater<T>>
class PriorityQueue {
    std::vector<T> heap_;  // contiguous storage only; heap logic is ours
    Higher higher_;

    static std::size_t parent(std::size_t i) { return (i - 1) / 2; }
    static std::size_t left(std::size_t i) { return 2 * i + 1; }
    static std::size_t right(std::size_t i) { return 2 * i + 2; }

    void siftUp(std::size_t i) {
        while (i > 0 && higher_(heap_[i], heap_[parent(i)])) {
            std::swap(heap_[i], heap_[parent(i)]);
            i = parent(i);
        }
    }

    void siftDown(std::size_t i) {
        const std::size_t n = heap_.size();
        while (true) {
            std::size_t best = i;
            std::size_t l = left(i), r = right(i);
            if (l < n && higher_(heap_[l], heap_[best])) best = l;
            if (r < n && higher_(heap_[r], heap_[best])) best = r;
            if (best == i) return;
            std::swap(heap_[i], heap_[best]);
            i = best;
        }
    }

public:
    explicit PriorityQueue(Higher higher = Higher()) : higher_(std::move(higher)) {}

    // Builds a heap from an arbitrary array in O(n) (Floyd's heapify).
    PriorityQueue(std::vector<T> items, Higher higher = Higher())
        : heap_(std::move(items)), higher_(std::move(higher)) {
        heapify();
    }

    void insert(T value) {
        heap_.push_back(std::move(value));
        siftUp(heap_.size() - 1);
    }

    T extractTop() {
        if (heap_.empty()) throw std::out_of_range("PriorityQueue::extractTop on empty heap");
        T top = std::move(heap_.front());
        heap_.front() = std::move(heap_.back());
        heap_.pop_back();
        if (!heap_.empty()) siftDown(0);
        return top;
    }

    const T& peek() const {
        if (heap_.empty()) throw std::out_of_range("PriorityQueue::peek on empty heap");
        return heap_.front();
    }

    // Restores the heap property for the whole array (bottom-up).
    void heapify() {
        if (heap_.size() < 2) return;
        for (std::size_t i = heap_.size() / 2; i-- > 0;) siftDown(i);
    }

    std::size_t size() const noexcept { return heap_.size(); }
    bool isEmpty() const noexcept { return heap_.empty(); }
    void clear() noexcept { heap_.clear(); }

    // Raw heap array (level order) - shown on the DSA page.
    const std::vector<T>& raw() const noexcept { return heap_; }

    // Elements in service order without destroying this heap.
    std::vector<T> drainCopy() const {
        PriorityQueue copy = *this;
        std::vector<T> out;
        out.reserve(copy.size());
        while (!copy.isEmpty()) out.push_back(copy.extractTop());
        return out;
    }

    // Verifies the heap invariant (used by tests).
    bool isValidHeap() const {
        for (std::size_t i = 1; i < heap_.size(); ++i)
            if (higher_(heap_[i], heap_[parent(i)])) return false;
        return true;
    }
};

}  // namespace dsa
