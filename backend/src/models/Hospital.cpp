#include "models/Hospital.hpp"

#include <cstdio>

namespace ercs {

Hospital::Hospital(int id, std::string name, std::string locationId, std::string contact, int totalCapacity,
                   int availableCapacity, std::vector<std::string> specialties, bool sample)
    : id_(id), name_(std::move(name)), locationId_(std::move(locationId)), contact_(std::move(contact)),
      specialties_(std::move(specialties)), sample_(sample) {
    setCapacity(totalCapacity, availableCapacity);
}

std::string Hospital::code() const {
    char buf[16];
    std::snprintf(buf, sizeof buf, "HSP-%02d", id_);
    return buf;
}

std::string Hospital::availability() const {
    if (status_ == HospitalStatus::Closed) return "Closed";
    if (availableCapacity_ <= 0) return "Full";
    if (totalCapacity_ > 0 && availableCapacity_ * 5 < totalCapacity_) return "Limited";
    return "Available";
}

double Hospital::occupancyPercent() const {
    if (totalCapacity_ <= 0) return 0.0;
    return 100.0 * (totalCapacity_ - availableCapacity_) / totalCapacity_;
}

void Hospital::setDetails(std::string name, std::string locationId, std::string contact,
                          std::vector<std::string> specialties) {
    name_ = std::move(name);
    locationId_ = std::move(locationId);
    contact_ = std::move(contact);
    specialties_ = std::move(specialties);
}

void Hospital::setCapacity(int total, int available) {
    if (total < 0 || available < 0 || available > total)
        throw ApiError::validation({{"availableCapacity", "Available capacity must be between 0 and total capacity."}});
    totalCapacity_ = total;
    availableCapacity_ = available;
}

int Hospital::admit(int patients) {
    int admitted = patients < availableCapacity_ ? patients : availableCapacity_;
    if (admitted < 0) admitted = 0;
    availableCapacity_ -= admitted;
    return admitted;
}

json Hospital::toJson() const {
    return json{{"id", id_},
                {"code", code()},
                {"name", name_},
                {"location", locationId_},
                {"contact", contact_},
                {"totalCapacity", totalCapacity_},
                {"availableCapacity", availableCapacity_},
                {"status", toString(status_)},
                {"availability", availability()},
                {"occupancyPercent", occupancyPercent()},
                {"specialties", specialties_},
                {"sample", sample_}};
}

Hospital Hospital::fromJson(const json& j) {
    Hospital h;
    h.id_ = j.at("id").get<int>();
    h.name_ = j.at("name").get<std::string>();
    h.locationId_ = j.at("location").get<std::string>();
    h.contact_ = j.value("contact", "");
    auto st = parseHospitalStatus(j.value("status", "Operational"));
    if (!st || h.id_ <= 0) throw std::runtime_error("invalid hospital record");
    h.status_ = *st;
    if (j.contains("specialties") && j["specialties"].is_array())
        for (const auto& s : j["specialties"])
            if (s.is_string()) h.specialties_.push_back(s.get<std::string>());
    h.sample_ = j.value("sample", false);
    h.setCapacity(j.at("totalCapacity").get<int>(), j.at("availableCapacity").get<int>());
    return h;
}

}  // namespace ercs
