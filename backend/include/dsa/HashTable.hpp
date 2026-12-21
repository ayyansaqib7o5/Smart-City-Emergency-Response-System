#pragma once
// =============================================================================
//  HashTable<K, V> - custom hash map with separate chaining
//
//  Used in the application for:
//    * Master store of emergencies keyed by emergency ID (O(1) average lookup)
//    * Master store of hospitals keyed by hospital ID
//    * Administrator accounts keyed by lower-case username
//    * Active login sessions keyed by session token
//
//  Collision handling: every bucket is the head of a singly linked chain;
//  colliding keys are prepended to the chain. When the load factor
//  (size / buckets) exceeds 0.75 the table doubles and rehashes.
//
//  Hash functions (dsa::Hasher):
//    integers - Knuth multiplicative hashing (key * 2654435761) mod 2^32
//    strings  - FNV-1a 64-bit
//
//  Complexity: insert / search / remove / update O(1) average, O(n) worst.
// =============================================================================
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace dsa {

template <typename K, typename Enable = void>
struct Hasher;

template <typename K>
struct Hasher<K, std::enable_if_t<std::is_integral_v<K>>> {
    std::size_t operator()(K key) const noexcept {
        std::uint64_t x = static_cast<std::uint64_t>(key);
        return static_cast<std::size_t>((x * 2654435761ULL) & 0xFFFFFFFFULL);
    }
};

template <>
struct Hasher<std::string> {
    std::size_t operator()(const std::string& key) const noexcept {
        std::uint64_t hash = 1469598103934665603ULL;  // FNV offset basis
        for (unsigned char c : key) {
            hash ^= c;
            hash *= 1099511628211ULL;                 // FNV prime
        }
        return static_cast<std::size_t>(hash);
    }
};

template <typename K, typename V, typename Hash = Hasher<K>>
class HashTable {
    struct Entry {
        K key;
        V value;
        Entry* next;
        Entry(K k, V v, Entry* n) : key(std::move(k)), value(std::move(v)), next(n) {}
    };

    std::vector<Entry*> buckets_;
    std::size_t size_ = 0;
    std::size_t collisions_ = 0;  // inserts that landed in a non-empty bucket
    Hash hash_;
    static constexpr double kMaxLoad = 0.75;

    std::size_t indexFor(const K& key, std::size_t bucketCount) const {
        return hash_(key) % bucketCount;
    }

    void freeAll() noexcept {
        for (Entry*& head : buckets_) {
            while (head) {
                Entry* n = head->next;
                delete head;
                head = n;
            }
        }
        size_ = 0;
    }

    void rehash(std::size_t newCount) {
        std::vector<Entry*> fresh(newCount, nullptr);
        collisions_ = 0;
        for (Entry* head : buckets_) {
            while (head) {
                Entry* next = head->next;
                std::size_t idx = indexFor(head->key, newCount);
                if (fresh[idx]) ++collisions_;
                head->next = fresh[idx];
                fresh[idx] = head;
                head = next;
            }
        }
        buckets_.swap(fresh);
    }

public:
    explicit HashTable(std::size_t initialBuckets = 16)
        : buckets_(initialBuckets < 1 ? 1 : initialBuckets, nullptr) {}
    ~HashTable() { freeAll(); }
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;
    HashTable(HashTable&& o) noexcept
        : buckets_(std::move(o.buckets_)), size_(std::exchange(o.size_, 0)),
          collisions_(std::exchange(o.collisions_, 0)) {
        o.buckets_.assign(16, nullptr);
    }

    // Inserts a new key. Returns false if the key already exists.
    bool insert(const K& key, V value) {
        if (search(key)) return false;
        if (static_cast<double>(size_ + 1) / buckets_.size() > kMaxLoad)
            rehash(buckets_.size() * 2);
        std::size_t idx = indexFor(key, buckets_.size());
        if (buckets_[idx]) ++collisions_;
        buckets_[idx] = new Entry(key, std::move(value), buckets_[idx]);
        ++size_;
        return true;
    }

    // Replaces the value of an existing key. Returns false if absent.
    bool update(const K& key, V value) {
        if (V* v = search(key)) {
            *v = std::move(value);
            return true;
        }
        return false;
    }

    // Insert or replace.
    void upsert(const K& key, V value) {
        if (!update(key, value)) insert(key, std::move(value));
    }

    V* search(const K& key) {
        for (Entry* e = buckets_[indexFor(key, buckets_.size())]; e; e = e->next)
            if (e->key == key) return &e->value;
        return nullptr;
    }
    const V* search(const K& key) const { return const_cast<HashTable*>(this)->search(key); }
    bool contains(const K& key) const { return search(key) != nullptr; }

    bool remove(const K& key) {
        Entry** link = &buckets_[indexFor(key, buckets_.size())];
        while (*link) {
            if ((*link)->key == key) {
                Entry* dead = *link;
                *link = dead->next;
                delete dead;
                --size_;
                return true;
            }
            link = &(*link)->next;
        }
        return false;
    }

    template <typename Fn>
    void forEach(Fn fn) const {
        for (Entry* head : buckets_)
            for (Entry* e = head; e; e = e->next) fn(e->key, e->value);
    }
    template <typename Fn>
    void forEachMutable(Fn fn) {
        for (Entry* head : buckets_)
            for (Entry* e = head; e; e = e->next) fn(e->key, e->value);
    }

    std::vector<V> values() const {
        std::vector<V> out;
        out.reserve(size_);
        forEach([&](const K&, const V& v) { out.push_back(v); });
        return out;
    }

    void clear() noexcept { freeAll(); collisions_ = 0; }

    // ---- statistics (DSA page / tests) -------------------------------------
    std::size_t size() const noexcept { return size_; }
    bool isEmpty() const noexcept { return size_ == 0; }
    std::size_t bucketCount() const noexcept { return buckets_.size(); }
    double loadFactor() const noexcept { return static_cast<double>(size_) / buckets_.size(); }
    std::size_t collisionCount() const noexcept { return collisions_; }
    std::size_t bucketIndex(const K& key) const { return indexFor(key, buckets_.size()); }
    std::size_t longestChain() const {
        std::size_t best = 0;
        for (Entry* head : buckets_) {
            std::size_t len = 0;
            for (Entry* e = head; e; e = e->next) ++len;
            if (len > best) best = len;
        }
        return best;
    }
    std::size_t usedBuckets() const {
        std::size_t used = 0;
        for (Entry* head : buckets_) used += head ? 1 : 0;
        return used;
    }
    std::vector<std::size_t> chainLengths() const {
        std::vector<std::size_t> out;
        out.reserve(buckets_.size());
        for (Entry* head : buckets_) {
            std::size_t len = 0;
            for (Entry* e = head; e; e = e->next) ++len;
            out.push_back(len);
        }
        return out;
    }
};

}  // namespace dsa
