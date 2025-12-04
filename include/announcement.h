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

// Address family for a prefix in an Announcement.
enum class AddressFamily : uint8_t {
    IPV4 = 4,
    IPV6 = 6
};

// Representation of a BGP announcement that travels through the AS network.
// Fields:
//  - `prefix`: textual CIDR (e.g. "8.8.8.0/24" or "2001:4860::/32")
//  - `af`: address family (IPv4 or IPv6)
//  - `as_path`: ordered list of ASNs seen so far (origin appears first at creation)
//  - `next_hop`: ASN where the announcement was received from (initially origin)
//  - `received_from`: relationship type describing how it was received
//  - `rov_invalid`: whether or not ROV-enabled ASes should reject this message
// DO NOT MUTATE ANNOUNCEMENTS! COPY THEM!
struct Announcement {
    const std::string prefix;
    const AddressFamily af;
    const std::vector<uint32_t> as_path;
    const uint32_t next_hop;
    const ReceivedFrom received_from;
    const bool rov_invalid;

    // Parameterized constructor only
    Announcement() = delete;
    Announcement(
        const std::string &prefix,
        AddressFamily af,
        uint32_t origin_asn,
        ReceivedFrom received_from,
        bool rov_invalid
    ) : prefix(prefix),
        af(af),
        as_path({origin_asn}),
        next_hop(origin_asn), 
        received_from(received_from),
        rov_invalid(rov_invalid) {};
    // Note that we use the default copy constructors

    // Utility: return a compact textual representation (for debugging).
    std::string toString() const;
};
