#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Relationship indicating where an announcement was received from.
enum class ReceivedFrom : uint8_t {
    UNKNOWN = 0,
    // Marks that this announcement was originated here (origin AS).
    // This relationship trumps other relationship types when making policy
    // decisions (i.e., an originated route is preferred as an origin).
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
struct Announcement {
    std::string prefix;
    AddressFamily af;
    std::vector<uint32_t> as_path;
    uint32_t next_hop;
    ReceivedFrom received_from;
    // Attribute indicating whether this announcement is considered invalid
    // (e.g., according to ROV-based origin validation). Defaults to false.
    bool rov_invalid = false;

    // Default constructor to allow container operations (map/operator[]).
    Announcement()
        : prefix(), af(AddressFamily::IPV4), as_path(), next_hop(0), received_from(ReceivedFrom::UNKNOWN) {}

    // Construct an initial announcement originated by `origin_asn`.
    Announcement(const std::string &prefix, AddressFamily af, uint32_t origin_asn,
                 ReceivedFrom received_from = ReceivedFrom::UNKNOWN,
                 bool rov_invalid = false);

    // Add a hop to the announcement when a new AS receives it. `from_asn`
    // is the ASN that sent the announcement to this AS. This appends the
    // ASN to the AS-Path, sets `next_hop` to `from_asn`, and records the
    // relationship it was received over.
    void addHop(uint32_t from_asn, ReceivedFrom rel);

    // Utility: return a compact textual representation (for debugging).
    std::string toString() const;
};
