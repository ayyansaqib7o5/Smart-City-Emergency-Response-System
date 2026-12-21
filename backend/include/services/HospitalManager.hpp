#pragma once
// HospitalManager - simulated hospitals in a dsa::HashTable<int, Hospital>.
#include <string>
#include <vector>

#include "dsa/HashTable.hpp"
#include "models/Hospital.hpp"
#include "services/CityNetwork.hpp"
#include "services/ListQuery.hpp"
#include "services/Persistable.hpp"

namespace ercs {

class HospitalManager : public Persistable {
public:
    HospitalManager() : store_(32) {}

    const Hospital& create(const json& body, const CityNetwork& city);
    const Hospital& update(int id, const json& body, const CityNetwork& city);
    const Hospital& setCapacity(int id, const json& body);
    Hospital remove(int id);
    const Hospital& restore(const Hospital& h);

    Hospital* find(int id) { return store_.search(id); }
    const Hospital* find(int id) const { return store_.search(id); }
    Hospital& get(int id);

    std::vector<Hospital> all() const;  // sorted by ID (quick sort)
    std::vector<Hospital> query(const ListQuery& q, ListMeta& meta) const;
    std::size_t size() const { return store_.size(); }
    const dsa::HashTable<int, Hospital>& table() const { return store_; }

    std::vector<std::string> storageNames() const override { return {"hospitals"}; }
    json serialize(const std::string&) const override;
    void deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) override;

private:
    dsa::HashTable<int, Hospital> store_;
    int nextId_ = 1;
};

}  // namespace ercs
