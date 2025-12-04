#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Relationship indicating where an announcement was received from.
enum class ReceivedFrom : uint8_t {
    ORIGIN,
    CUSTOMER,
    PEER,
    PROVIDER
};

// Representation of a BGP announcement that travels through the AS network.
// Fields:
//  - `prefix`: textual CIDR (e.g. "8.8.8.0/24" or "2001:4860::/32")
//  - `as_path`: ordered list of ASNs seen so far (origin appears first at creation)
//  - `next_hop`: ASN where the announcement was received from (initially origin)
//  - `received_from`: relationship type describing how it was received
//  - `rov_invalid`: whether or not ROV-enabled ASes should reject this message
// DO NOT MUTATE ANNOUNCEMENTS! COPY THEM!
struct Announcement {
    std::string prefix;
    std::vector<uint32_t> as_path;
    uint32_t next_hop;
    ReceivedFrom received_from;
    bool rov_invalid;

    // Parameterized constructor only
    Announcement() = delete;

    // Creating a new announcement in main()
    Announcement(
        const std::string &prefix,
        uint32_t origin_asn,
        ReceivedFrom received_from,
        bool rov_invalid
    ) : prefix(prefix),
        as_path({origin_asn}),
        next_hop(origin_asn), 
        received_from(received_from),
        rov_invalid(rov_invalid) {};
    
    // Using an existing one as a template
    // Invoke with: Announcement clone = Announcement(original, ASN);
    Announcement(
        const Announcement& other,
        uint32_t next_hop
    ) : prefix(other.prefix),
        as_path(other.as_path),
        next_hop(next_hop),
        received_from(other.received_from),
        rov_invalid(other.rov_invalid)
    {
        as_path.push_back(next_hop);
    }

    // Utility: return a compact textual representation (for debugging).
    std::string toString() const;
};
