#pragma once
// =============================================================================
//  Sorting algorithms (all custom, no std::sort)
//
//  Every algorithm takes a `less(a, b)` comparator, so the same code sorts
//  emergencies by ID, severity, registration time or status, vehicles by name,
//  hospitals by capacity, etc. The API exposes ?sort=<field>&algo=<name> so
//  each algorithm is actually executed by the application.
//
//  Algorithm        Time (avg / worst)     Space     Stable
//  Bubble sort      O(n^2) / O(n^2)        O(1)      yes   (early exit if sorted)
//  Selection sort   O(n^2) / O(n^2)        O(1)      no
//  Insertion sort   O(n^2) / O(n^2)        O(1)      yes   (O(n) when nearly sorted)
//  Merge sort       O(n log n)             O(n)      yes
//  Quick sort       O(n log n) / O(n^2)    O(log n)  no    (median-of-three pivot)
//  Heap sort        O(n log n)             O(1)      no
// =============================================================================
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace dsa {

struct SortStats {
    std::size_t comparisons = 0;
    std::size_t moves = 0;  // swaps or element writes
};

enum class SortAlgorithm { Bubble, Selection, Insertion, Merge, Quick, Heap };

inline const char* sortAlgorithmName(SortAlgorithm a) {
    switch (a) {
        case SortAlgorithm::Bubble: return "bubble";
        case SortAlgorithm::Selection: return "selection";
        case SortAlgorithm::Insertion: return "insertion";
        case SortAlgorithm::Merge: return "merge";
        case SortAlgorithm::Quick: return "quick";
        case SortAlgorithm::Heap: return "heap";
    }
    return "merge";
}

// Parses an algorithm name; unknown names fall back to merge sort.
inline SortAlgorithm parseSortAlgorithm(const std::string& name, bool* ok = nullptr) {
    static const std::pair<const char*, SortAlgorithm> table[] = {
        {"bubble", SortAlgorithm::Bubble}, {"selection", SortAlgorithm::Selection},
        {"insertion", SortAlgorithm::Insertion}, {"merge", SortAlgorithm::Merge},
        {"quick", SortAlgorithm::Quick}, {"heap", SortAlgorithm::Heap}};
    for (const auto& [n, a] : table) {
        if (name == n) {
            if (ok) *ok = true;
            return a;
        }
    }
    if (ok) *ok = false;
    return SortAlgorithm::Merge;
}

namespace detail {
template <typename T>
void swapCount(T& a, T& b, SortStats& s) {
    std::swap(a, b);
    ++s.moves;
}
}  // namespace detail

// ---- Bubble sort: repeatedly swap adjacent out-of-order pairs -------------
template <typename T, typename Less>
void bubbleSort(std::vector<T>& a, Less less, SortStats& s) {
    const std::size_t n = a.size();
    for (std::size_t pass = 0; pass + 1 < n; ++pass) {
        bool swapped = false;
        for (std::size_t j = 0; j + 1 < n - pass; ++j) {
            ++s.comparisons;
            if (less(a[j + 1], a[j])) {
                detail::swapCount(a[j], a[j + 1], s);
                swapped = true;
            }
        }
        if (!swapped) break;  // already sorted
    }
}

// ---- Selection sort: select the minimum of the unsorted suffix ------------
template <typename T, typename Less>
void selectionSort(std::vector<T>& a, Less less, SortStats& s) {
    const std::size_t n = a.size();
    for (std::size_t i = 0; i + 1 < n; ++i) {
        std::size_t minIdx = i;
        for (std::size_t j = i + 1; j < n; ++j) {
            ++s.comparisons;
            if (less(a[j], a[minIdx])) minIdx = j;
        }
        if (minIdx != i) detail::swapCount(a[i], a[minIdx], s);
    }
}

// ---- Insertion sort: insert each element into the sorted prefix -----------
template <typename T, typename Less>
void insertionSort(std::vector<T>& a, Less less, SortStats& s) {
    for (std::size_t i = 1; i < a.size(); ++i) {
        T key = std::move(a[i]);
        std::size_t j = i;
        while (j > 0) {
            ++s.comparisons;
            if (!less(key, a[j - 1])) break;
            a[j] = std::move(a[j - 1]);
            ++s.moves;
            --j;
        }
        a[j] = std::move(key);
        ++s.moves;
    }
}

// ---- Merge sort: divide, sort halves, merge (stable) ----------------------
namespace detail {
template <typename T, typename Less>
void mergeSortRange(std::vector<T>& a, std::vector<T>& buf, std::size_t lo, std::size_t hi, Less& less,
                    SortStats& s) {
    if (hi - lo < 2) return;
    std::size_t mid = lo + (hi - lo) / 2;
    mergeSortRange(a, buf, lo, mid, less, s);
    mergeSortRange(a, buf, mid, hi, less, s);
    std::size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        ++s.comparisons;
        // take from the right only if strictly smaller -> stability
        if (less(a[j], a[i])) buf[k++] = std::move(a[j++]);
        else buf[k++] = std::move(a[i++]);
        ++s.moves;
    }
    while (i < mid) { buf[k++] = std::move(a[i++]); ++s.moves; }
    while (j < hi) { buf[k++] = std::move(a[j++]); ++s.moves; }
    for (std::size_t t = lo; t < hi; ++t) a[t] = std::move(buf[t]);
}
}  // namespace detail

template <typename T, typename Less>
void mergeSort(std::vector<T>& a, Less less, SortStats& s) {
    if (a.size() < 2) return;
    std::vector<T> buf(a.size());
    detail::mergeSortRange(a, buf, 0, a.size(), less, s);
}

// ---- Quick sort: partition around a median-of-three pivot -----------------
namespace detail {
template <typename T, typename Less>
std::size_t partition(std::vector<T>& a, std::size_t lo, std::size_t hi, Less& less, SortStats& s) {
    // hi is inclusive. Median-of-three moves a good pivot to a[hi].
    std::size_t mid = lo + (hi - lo) / 2;
    ++s.comparisons; if (less(a[mid], a[lo])) swapCount(a[mid], a[lo], s);
    ++s.comparisons; if (less(a[hi], a[lo])) swapCount(a[hi], a[lo], s);
    ++s.comparisons; if (less(a[mid], a[hi])) swapCount(a[mid], a[hi], s);
    // Lomuto partition with pivot a[hi]
    std::size_t store = lo;
    for (std::size_t i = lo; i < hi; ++i) {
        ++s.comparisons;
        if (less(a[i], a[hi])) {
            if (i != store) swapCount(a[i], a[store], s);
            ++store;
        }
    }
    if (store != hi) swapCount(a[store], a[hi], s);
    return store;
}

template <typename T, typename Less>
void quickSortRange(std::vector<T>& a, std::size_t lo, std::size_t hi, Less& less, SortStats& s) {
    // Recurse into the smaller side and loop on the larger -> O(log n) stack.
    while (lo < hi) {
        std::size_t p = partition(a, lo, hi, less, s);
        if (p - lo < hi - p) {
            if (p > lo) quickSortRange(a, lo, p - 1, less, s);
            lo = p + 1;
        } else {
            quickSortRange(a, p + 1, hi, less, s);
            if (p == 0) break;
            hi = p - 1;
        }
    }
}
}  // namespace detail

template <typename T, typename Less>
void quickSort(std::vector<T>& a, Less less, SortStats& s) {
    if (a.size() < 2) return;
    detail::quickSortRange(a, 0, a.size() - 1, less, s);
}

// ---- Heap sort: build a max-heap in place, then repeatedly move the max ---
namespace detail {
template <typename T, typename Less>
void heapSiftDown(std::vector<T>& a, std::size_t i, std::size_t n, Less& less, SortStats& s) {
    while (true) {
        std::size_t largest = i, l = 2 * i + 1, r = 2 * i + 2;
        if (l < n) { ++s.comparisons; if (less(a[largest], a[l])) largest = l; }
        if (r < n) { ++s.comparisons; if (less(a[largest], a[r])) largest = r; }
        if (largest == i) return;
        swapCount(a[i], a[largest], s);
        i = largest;
    }
}
}  // namespace detail

template <typename T, typename Less>
void heapSort(std::vector<T>& a, Less less, SortStats& s) {
    const std::size_t n = a.size();
    if (n < 2) return;
    for (std::size_t i = n / 2; i-- > 0;) detail::heapSiftDown(a, i, n, less, s);
    for (std::size_t end = n - 1; end > 0; --end) {
        detail::swapCount(a[0], a[end], s);
        detail::heapSiftDown(a, 0, end, less, s);
    }
}

// ---- dispatcher ------------------------------------------------------------
template <typename T, typename Less>
SortStats sortWith(SortAlgorithm algo, std::vector<T>& a, Less less) {
    SortStats s;
    switch (algo) {
        case SortAlgorithm::Bubble: bubbleSort(a, less, s); break;
        case SortAlgorithm::Selection: selectionSort(a, less, s); break;
        case SortAlgorithm::Insertion: insertionSort(a, less, s); break;
        case SortAlgorithm::Merge: mergeSort(a, less, s); break;
        case SortAlgorithm::Quick: quickSort(a, less, s); break;
        case SortAlgorithm::Heap: heapSort(a, less, s); break;
    }
    return s;
}

template <typename T, typename Less>
bool isSorted(const std::vector<T>& a, Less less) {
    for (std::size_t i = 1; i < a.size(); ++i)
        if (less(a[i], a[i - 1])) return false;
    return true;
}

}  // namespace dsa
