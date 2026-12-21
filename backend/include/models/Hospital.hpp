#pragma once
// Hospital - simulated facility with bed capacity (not real-time data).
#include <string>
#include <vector>

#include "core/Errors.hpp"
#include "models/Enums.hpp"

namespace ercs {

class Hospital {
public:
    Hospital() = default;
    Hospital(int id, std::string name, std::string locationId, std::string contact, int totalCapacity,
             int availableCapacity, std::vector<std::string> specialties, bool sample = false);

    int id() const noexcept { return id_; }
    std::string code() const;  // "HSP-01"
    const std::string& name() const noexcept { return name_; }
    const std::string& locationId() const noexcept { return locationId_; }
    const std::string& contact() const noexcept { return contact_; }
    int totalCapacity() const noexcept { return totalCapacity_; }
    int availableCapacity() const noexcept { return availableCapacity_; }
    HospitalStatus status() const noexcept { return status_; }
    const std::vector<std::string>& specialties() const noexcept { return specialties_; }
    bool isSample() const noexcept { return sample_; }

    // Derived availability label: Closed / Full / Limited (<20% free) / Available
    std::string availability() const;
    bool canAdmit() const noexcept { return status_ == HospitalStatus::Operational && availableCapacity_ > 0; }
    double occupancyPercent() const;

    void setDetails(std::string name, std::string locationId, std::string contact, std::vector<std::string> specialties);
    // Validates 0 <= available <= total.
    void setCapacity(int total, int available);
    void setStatus(HospitalStatus s) { status_ = s; }
    // Admits patients from a completed medical dispatch; returns admitted count.
    int admit(int patients);

    json toJson() const;
    static Hospital fromJson(const json& j);

private:
    int id_ = 0;
    std::string name_;
    std::string locationId_;
    std::string contact_;
    int totalCapacity_ = 0;
    int availableCapacity_ = 0;
    HospitalStatus status_ = HospitalStatus::Operational;
    std::vector<std::string> specialties_;
    bool sample_ = false;
};

}  // namespace ercs
