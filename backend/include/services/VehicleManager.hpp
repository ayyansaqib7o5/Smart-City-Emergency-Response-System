#pragma once
// =============================================================================
//  VehicleManager
//
//  store_      dsa::AVLTree<int, shared_ptr<ResponseVehicle>>
//              balanced master index of polymorphic vehicles by ID
//  rotation_   one dsa::CircularQueue<int> per vehicle type
//              round-robin order used to break ties between equally close
//              vehicles, so the same unit is not always chosen
// =============================================================================
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "dsa/AVLTree.hpp"
#include "dsa/CircularQueue.hpp"
#include "models/Vehicle.hpp"
#include "services/CityNetwork.hpp"
#include "services/ListQuery.hpp"
#include "services/Persistable.hpp"

namespace ercs {

class VehicleManager : public Persistable {
public:
    using VehiclePtr = std::shared_ptr<ResponseVehicle>;

    const ResponseVehicle& create(const json& body, const CityNetwork& city, std::int64_t now);
    const ResponseVehicle& update(int id, const json& body, const CityNetwork& city);
    json remove(int id);                // returns snapshot JSON (for undo)
    const ResponseVehicle& restore(const json& snapshot);

    ResponseVehicle* find(int id);
    const ResponseVehicle* find(int id) const;
    ResponseVehicle& get(int id);

    std::vector<VehiclePtr> all() const;  // AVL inorder = ascending ID
    std::vector<VehiclePtr> query(const ListQuery& q, ListMeta& meta) const;
    std::size_t size() const { return store_.size(); }
    int countByStatus(VehicleStatus s) const;

    // Round-robin support (CircularQueue)
    int preferredInRotation(VehicleType type, const std::vector<int>& tiedIds) const;
    void advanceRotation(VehicleType type, int servedVehicleId);
    std::vector<int> rotationOrder(VehicleType type) const;
    const dsa::CircularQueue<int>& rotation(VehicleType type) const { return rotation_[static_cast<int>(type)]; }

    const dsa::AVLTree<int, VehiclePtr>& tree() const { return store_; }

    std::vector<std::string> storageNames() const override { return {"vehicles"}; }
    json serialize(const std::string&) const override;
    void deserialize(const std::string&, const json& data, std::vector<std::string>& warnings) override;

private:
    VehicleDetails readDetails(const json& body, const VehicleDetails* existing, const CityNetwork& city,
                               json& errors, int selfId) const;
    void rebuildRotations();

    dsa::AVLTree<int, VehiclePtr> store_;
    std::array<dsa::CircularQueue<int>, 3> rotation_{dsa::CircularQueue<int>(1), dsa::CircularQueue<int>(1),
                                                     dsa::CircularQueue<int>(1)};
    int nextId_ = 1;
};

}  // namespace ercs
