#pragma once
// =============================================================================
//  EmergencyManager
//
//  Data structures:
//    store_    dsa::HashTable<int, Emergency>  master store, O(1) lookup by ID
//    idIndex_  dsa::BST<int, int64>            ordered ID index (inorder =
//                                              ascending IDs -> binary search)
//    history_  dsa::LinkedList<int>            closed (completed/cancelled)
//                                              emergencies, newest first
//  Listing uses the custom sorting algorithms (selectable) and linear /
//  binary search.
// =============================================================================
#include <cstdint>
#include <string>
#include <vector>

#include "dsa/BST.hpp"
#include "dsa/HashTable.hpp"
#include "dsa/LinkedList.hpp"
#include "models/Emergency.hpp"
#include "services/CityNetwork.hpp"
#include "services/ListQuery.hpp"
#include "services/Persistable.hpp"

namespace ercs {

class EmergencyManager : public Persistable {
public:
    EmergencyManager() : store_(64) {}

    const Emergency& create(const json& body, const CityNetwork& city, const std::string& actor, std::int64_t now);
    const Emergency& update(int id, const json& body, const CityNetwork& city, std::int64_t now);
    // Removes a record that is not on an active dispatch; returns a copy (for undo).
    Emergency remove(int id);
    // Re-inserts a previously removed record (undo of delete).
    const Emergency& restore(const Emergency& e);
    // Inserts a fully-built record with a fresh ID (sample data seeding).
    const Emergency& insertNew(EmergencyType type, Severity severity, const std::string& callerName,
                               const std::string& callerPhone, const std::string& description,
                               const std::string& location, int people, std::int64_t createdAt, bool sample);

    Emergency* find(int id) { return store_.search(id); }
    const Emergency* find(int id) const { return store_.search(id); }
    Emergency& get(int id);
    const Emergency& get(int id) const;

    // Binary search over the BST's inorder (sorted) ID sequence.
    long binaryFindIndex(int id, dsa::SearchStats& stats) const;

    std::vector<Emergency> all() const { return store_.values(); }
    std::vector<Emergency> query(ListQuery q, ListMeta& meta) const;
    std::vector<Emergency> historyList() const;  // traversal of history_ (newest first)

    // Called by the dispatch workflow when an emergency closes / reopens.
    void addToHistory(int id);
    void removeFromHistory(int id) { history_.remove(id); }

    std::size_t size() const { return store_.size(); }
    const dsa::HashTable<int, Emergency>& table() const { return store_; }
    const dsa::BST<int, std::int64_t>& idIndex() const { return idIndex_; }
    const dsa::LinkedList<int>& history() const { return history_; }

    // Comparator factory used by query() and the DSA sorting benchmark.
    static bool lessBy(const std::string& field, const Emergency& a, const Emergency& b);

    std::vector<std::string> storageNames() const override { return {"emergencies"}; }
    json serialize(const std::string&) const override;
    void deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) override;

private:
    void indexInsert(const Emergency& e);

    dsa::HashTable<int, Emergency> store_;
    dsa::BST<int, std::int64_t> idIndex_;
    dsa::LinkedList<int> history_;
    int nextId_ = 1001;
};

// Parses "EM-1001", "em1001" or "1001" into 1001; returns 0 if not an ID.
int parseEmergencyCode(const std::string& text);

}  // namespace ercs
