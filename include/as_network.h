#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// NOTE: This is a placeholder class for what will eventually become the AS graph nodes
struct Entry {
    int a;
    int b;
    int c;
    std::string proto;
};

// Note that we do not directly create ASes, we create an ASNetwork and add to it instead
struct AS {
    uint32_t ASN;
    std::vector<uint32_t> providers;
    std::vector<uint32_t> customers;
    std::vector<uint32_t> peers;
};

class ASNetwork {
public:
    // Node list indexed by compact integer ID
    std::vector<AS> nodes;

    // Mapping ASN -> compact index (in case ASNs are sparse)
    std::unordered_map<uint32_t, uint32_t> asn_to_index;

    // For cycle detection (topological order)
    std::vector<uint32_t> topo_order;     // list of node indices in topological order
    std::vector<uint32_t> topo_position;  // inverse: position[node] = index in topo_order

    // Functions to add nodes and edges
    void addAS(uint32_t asn);
    bool addProviderCustomer(uint32_t provider_asn, uint32_t customer_asn);
    void addPeer(uint32_t a, uint32_t b);

    // Cycle detection
    bool graphHasProviderCustomerCycle() const;
};