#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

#include "announcement.h"

// Representation of a single Autonomous System (AS) in the network.
// Note that we do not directly create ASes; we create an ASNetwork and add to it instead.
struct AS {
    uint32_t ASN;
    std::vector<uint32_t> providers;
    std::vector<uint32_t> customers;
    std::vector<uint32_t> peers;
    bool rov_enabled;
    std::unordered_map<std::string, Announcement> local_RIB;

    // Output string representation of this AS. (Excludes the ASN)
    // Not called directly - called by ASNetwork's method of the same name.
    // All lines in the string are indented by one tab for readability.
    std::string to_string() const;

    // Creates a new copy of an announcement, prepending itself, and stores it in its local RIB.
    // Parameters:
    //  - ann: the announcement to copy to this ASN.
    // Does not return anything.
    void store_announcement(const Announcement& ann);
};

// A lightweight graph structure that stores AS nodes and their relationships.
// The network keeps a compact index-based node list (`nodes`) to keep track of ASes.
class ASNetwork {
public:
    // Map from ASN to AS structure.
    // Each entry is an `AS` storing adjacency lists as ASNs.
    std::unordered_map<uint32_t, AS> nodes;

    // Output string representation of every AS in this AS Network, including their ASNs.
    std::string to_string() const;

    // Add the given ASN to the network if it is not already present.
    // Parameters:
    //  - asn: numeric ASN to add
    //  - rov_enabled: whether or not this AS should drop rov_invalid announcements
    // Behavior:
    //  - If the ASN already exists this is a no-op.
    //  - Adds a new `AS` entry to `nodes` and updates `asn_to_index`.
    void addAS(uint32_t asn, bool rov_enabled);

    // Add a provider -> customer relationship to the network.
    // Parameters:
    //  - provider_asn: ASN of the provider
    //  - customer_asn: ASN of the customer
    // Returns:
    //  - true on success
    // Behavior:
    //  - Both ASNs must already be present in the AS Network for this to work properly
    //  - Updates the provider's `customers` list and the customer's
    //    `providers` list. Duplicate relationships are not added twice.
    bool addProviderCustomer(uint32_t provider_asn, uint32_t customer_asn);

    // Add a symmetric peer relationship between `a` and `b`.
    // Parameters:
    //  - a: ASN of first peer
    //  - b: ASN of second peer
    // Behavior:
    //  - Both ASNs must already be present in the AS Network for this to work properly
    //  - Adds each ASN to the other's `peers` list if not already present.
    void addPeer(uint32_t a, uint32_t b);

    // Check whether the provider->customer directed graph contains a cycle.
    // Returns:
    //  - true if a cycle exists, false otherwise.
    // Notes:
    //  - The check inspects `nodes[].customers` edges and uses the
    //    `asn_to_index` mapping to traverse the graph.
    bool graphHasProviderCustomerCycle() const;

    // Propagate a single announcement through the network.
    // This performs a BFS-style propagation starting from the announcement's
    // origin (announcement's `next_hop` or first element of `as_path`).
    // It installs the announcement at the origin and forwards to neighbors,
    // performing AS-PATH loop checks. Export rules are minimal (don't send
    // back to the AS the announcement came from).
    void propagateAnnouncement(const Announcement &ann);

    // Dump installed routes for every AS into a CSV string with columns:
    // `asn,prefix,as_path` where `as_path` is the space-separated AS-PATH.
    // Returns the CSV contents as a string.
    std::string dumpInstalledRoutesCSV() const;
};