#include "announcement.h"
#include <sstream>

std::string Announcement::toString() const {
    std::ostringstream oss;
    oss << prefix << " path:";
    for (size_t i = 0; i < as_path.size(); ++i) {
        if (i) oss << ",";
        oss << as_path[i];
    }
    oss << " next_hop:" << next_hop << " via:";
    switch (received_from) {
        case ReceivedFrom::ORIGIN: oss << "origin"; break;
        case ReceivedFrom::CUSTOMER: oss << "customer"; break;
        case ReceivedFrom::PEER: oss << "peer"; break;
        case ReceivedFrom::PROVIDER: oss << "provider"; break;
        default: oss << "unknown"; break;
    }
    oss << " rov_invalid:" << (rov_invalid ? "True" : "False");
    return oss.str();
}

Announcement& Announcement::copyToASN(const uint32_t next_hop) const {
    Announcement clone = Announcement(
        prefix,
        next_hop,
        received_from,
        rov_invalid
    );
    for (uint32_t i : as_path) {
        clone.as_path.push_back(i);
    }

    return clone;
}
