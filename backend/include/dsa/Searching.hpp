#pragma once
// =============================================================================
//  Searching algorithms
//
//  linearSearch - O(n). Scans an unsorted sequence. Used for free-text record
//                 search (caller name, description, location, vehicle name).
//  binarySearch - O(log n). Requires a sequence sorted ascending by the key.
//                 Used for "find emergency by ID" over the ID-sorted sequence
//                 produced by the BST inorder traversal, and for hospital /
//                 vehicle lookup on sorted ID arrays.
//
//  Both report the number of comparisons performed, so the DSA page can show
//  the practical difference between O(n) and O(log n).
// =============================================================================
#include <cstddef>
#include <vector>

namespace dsa {

struct SearchStats {
    std::size_t comparisons = 0;
};

// Returns the index of the first element satisfying pred, or -1.
template <typename T, typename Pred>
long linearSearch(const std::vector<T>& items, Pred pred, SearchStats* stats = nullptr) {
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (stats) ++stats->comparisons;
        if (pred(items[i])) return static_cast<long>(i);
    }
    return -1;
}

// Returns indices of all elements satisfying pred (full linear scan).
template <typename T, typename Pred>
std::vector<std::size_t> linearSearchAll(const std::vector<T>& items, Pred pred, SearchStats* stats = nullptr) {
    std::vector<std::size_t> hits;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (stats) ++stats->comparisons;
        if (pred(items[i])) hits.push_back(i);
    }
    return hits;
}

// Iterative binary search over `sorted` (ascending by keyOf). Returns index or -1.
template <typename T, typename Key, typename KeyOf>
long binarySearch(const std::vector<T>& sorted, const Key& key, KeyOf keyOf, SearchStats* stats = nullptr) {
    long lo = 0, hi = static_cast<long>(sorted.size()) - 1;
    while (lo <= hi) {
        long mid = lo + (hi - lo) / 2;  // avoids overflow of (lo + hi)
        const auto& midKey = keyOf(sorted[static_cast<std::size_t>(mid)]);
        if (stats) ++stats->comparisons;
        if (midKey == key) return mid;
        if (midKey < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

// Convenience overload for sequences of keys.
template <typename T>
long binarySearch(const std::vector<T>& sorted, const T& key, SearchStats* stats = nullptr) {
    return binarySearch(sorted, key, [](const T& v) -> const T& { return v; }, stats);
}

}  // namespace dsa
