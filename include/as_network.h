#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// Forward declaration for policy objects attached to AS nodes.
class Policy;
// Forward declaration for announcement type (defined in announcement.h)
struct Announcement;

// Representation of a single Autonomous System (AS) in the network.
// Fields store the numeric ASN and adjacency lists represented as ASNs.
// - `providers`: list of ASNs that are providers for this AS
// - `customers`: list of ASNs that are customers of this AS
// - `peers`: list of ASNs that this AS peers with
// Note that we do not directly create ASes; we create an ASNetwork and add to it instead.
struct AS {
    uint32_t ASN;
    std::vector<uint32_t> providers;
    std::vector<uint32_t> customers;
    std::vector<uint32_t> peers;

    // Propagation rank used when flattening provider->customer hierarchy.
    // `UINT32_MAX` means unassigned.
    uint32_t propagation_rank = UINT32_MAX;
    
    // Pointer to the routing policy object (owned externally).
    // Every AS may optionally hold a pointer to a concrete `Policy`.
    Policy *policy = nullptr;
};

// A lightweight graph structure that stores AS nodes and their relationships.
// The network keeps both a compact index-based node list (`nodes`) and a
// mapping from ASN -> compact index (`asn_to_index`) to allow efficient
// storage even when ASN values are sparse.
class ASNetwork {
public:
    // Node list indexed by compact integer ID. Each entry is an `AS` storing
    // adjacency lists as ASNs (not indices).
    std::vector<AS> nodes;

    // Mapping from ASN -> compact index in `nodes`.
    std::unordered_map<uint32_t, uint32_t> asn_to_index;

    // Optional structures used for topological ordering and cycle detection.
    // `topo_order` is a list of node indices in (attempted) topological order.
    // `topo_position` maps node index -> position in `topo_order`.
    std::vector<uint32_t> topo_order;     // list of node indices in topological order
    std::vector<uint32_t> topo_position;  // inverse: position[node] = index in topo_order

    // Add the given ASN to the network if it is not already present.
    // Parameters:
    //  - asn: numeric ASN to add
    // Behavior:
    //  - If the ASN already exists this is a no-op.
    //  - Adds a new `AS` entry to `nodes` and updates `asn_to_index`.
    void addAS(uint32_t asn);

    // Add a provider -> customer relationship to the network.
    // Parameters:
    //  - provider_asn: ASN of the provider
    //  - customer_asn: ASN of the customer
    // Returns:
    //  - true on success
    // Behavior:
    //  - Ensures both ASes exist (creates them if necessary).
    //  - Updates the provider's `customers` list and the customer's
    //    `providers` list. Duplicate relationships are not added twice.
    bool addProviderCustomer(uint32_t provider_asn, uint32_t customer_asn);

    // Add a symmetric peer relationship between `a` and `b`.
    // Parameters:
    //  - a: ASN of first peer
    //  - b: ASN of second peer
    // Behavior:
    //  - Ensures both ASes exist (creates them if necessary).
    //  - Adds each ASN to the other's `peers` list if not already present.
    void addPeer(uint32_t a, uint32_t b);

    // Check whether the provider->customer directed graph contains a cycle.
    // Returns:
    //  - true if a cycle exists, false otherwise.
    // Notes:
    //  - The check inspects `nodes[].customers` edges and uses the
    //    `asn_to_index` mapping to traverse the graph.
    bool graphHasProviderCustomerCycle() const;

    // Compute propagation ranks (flatten the DAG into layers).
    // Returns a vector where index 0 is the set of ASNs with no customers
    // (rank 0), index 1 contains providers of rank 0 ASes (rank 1), etc.
    // This also writes the rank into each `AS::propagation_rank`.
    std::vector<std::vector<uint32_t>> computePropagationRanks();

    // Propagate a single announcement through the network.
    // This performs a BFS-style propagation starting from the announcement's
    // origin (announcement's `next_hop` or first element of `as_path`).
    // It installs the announcement at the origin and forwards to neighbors,
    // performing AS-PATH loop checks. Export rules are minimal (don't send
    // back to the AS the announcement came from).
    void propagateAnnouncement(const Announcement &ann);

    // Dump installed routes for every AS into a CSV file with columns:
    // `asn,prefix,as_path` where `as_path` is the space-separated AS-PATH.
    // The method throws on file I/O errors.
    void dumpInstalledRoutesCSV(const std::string &filePath) const;
};