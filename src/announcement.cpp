#include "announcement.h"
#include <sstream>

Announcement::Announcement(const std::string &prefix_, AddressFamily af_, uint32_t origin_asn,
                           ReceivedFrom received_from_, bool rov_invalid_) :
    prefix(prefix_), af(af_), as_path(), next_hop(origin_asn), received_from(received_from_), rov_invalid(rov_invalid_) {
    // The AS-Path initially contains only the origin ASN.
    as_path.push_back(origin_asn);
}

void Announcement::addHop(uint32_t from_asn, ReceivedFrom rel) {
    // When a new AS forwards/receives the announcement, record the ASN
    // on the AS-Path and update next_hop/received_from.
    as_path.push_back(from_asn);
    next_hop = from_asn;
    received_from = rel;
}

std::string Announcement::toString() const {
    std::ostringstream oss;
    oss << (af == AddressFamily::IPV4 ? "IPv4" : "IPv6") << " " << prefix << " path:";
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
