#include "as_network.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <queue>

void ASNetwork::addAS(uint32_t asn) {
    if (asn_to_index.find(asn) != asn_to_index.end()) return;
    uint32_t idx = static_cast<uint32_t>(nodes.size());
    AS entry;
    entry.ASN = asn;
    nodes.push_back(std::move(entry));
    asn_to_index[asn] = idx;
    // keep topo structures in sync (simple append)
    topo_order.push_back(idx);
    topo_position.push_back(idx);
}

bool ASNetwork::addProviderCustomer(uint32_t provider_asn, uint32_t customer_asn) {
    // ensure nodes exist
    addAS(provider_asn);
    addAS(customer_asn);
    uint32_t pidx = asn_to_index[provider_asn];
    uint32_t cidx = asn_to_index[customer_asn];

    // avoid duplicate entries (store ASNs in lists)
    auto &prov_customers = nodes[pidx].customers;
    if (std::find(prov_customers.begin(), prov_customers.end(), customer_asn) == prov_customers.end()) {
        prov_customers.push_back(customer_asn);
    }

    auto &cust_providers = nodes[cidx].providers;
    if (std::find(cust_providers.begin(), cust_providers.end(), provider_asn) == cust_providers.end()) {
        cust_providers.push_back(provider_asn);
    }

    return true;
}

void ASNetwork::addPeer(uint32_t a, uint32_t b) {
    addAS(a);
    addAS(b);
    uint32_t aidx = asn_to_index[a];
    uint32_t bidx = asn_to_index[b];

    auto &apeers = nodes[aidx].peers;
    if (std::find(apeers.begin(), apeers.end(), b) == apeers.end()) apeers.push_back(b);

    auto &bpeers = nodes[bidx].peers;
    if (std::find(bpeers.begin(), bpeers.end(), a) == bpeers.end()) bpeers.push_back(a);
}

bool ASNetwork::graphHasProviderCustomerCycle() const {
    // Detect cycles in provider->customer edges using DFS
    size_t n = nodes.size();
    enum State : uint8_t { UNVISITED = 0, VISITING = 1, VISITED = 2 };
    std::vector<uint8_t> state(n, UNVISITED);

    std::function<bool(uint32_t)> dfs = [&](uint32_t idx) -> bool {
        state[idx] = VISITING;
        for (uint32_t cust_asn : nodes[idx].customers) {
            auto it = asn_to_index.find(cust_asn);
            if (it == asn_to_index.end()) continue;
            uint32_t j = it->second;
            if (state[j] == VISITING) return true; // back-edge -> cycle
            if (state[j] == UNVISITED) {
                if (dfs(j)) return true;
            }
        }
        state[idx] = VISITED;
        return false;
    };

    for (uint32_t i = 0; i < n; ++i) {
        if (state[i] == UNVISITED) {
            if (dfs(i)) return true;
        }
    }
    return false;
}

std::vector<std::vector<uint32_t>> ASNetwork::computePropagationRanks() {
    const uint32_t UNASSIGNED = std::numeric_limits<uint32_t>::max();
    size_t n = nodes.size();

    // initialize ranks to unassigned
    for (size_t i = 0; i < n; ++i) nodes[i].propagation_rank = UNASSIGNED;

    std::queue<uint32_t> q;

    // Start with ASes that have no customers (leafs in customer->provider graph)
    for (size_t i = 0; i < n; ++i) {
        if (nodes[i].customers.empty()) {
            nodes[i].propagation_rank = 0;
            q.push(static_cast<uint32_t>(i));
        }
    }

    // BFS upward: for each node, assign providers rank = node.rank + 1
    while (!q.empty()) {
        uint32_t idx = q.front(); q.pop();
        uint32_t r = nodes[idx].propagation_rank;
        for (uint32_t prov_asn : nodes[idx].providers) {
            auto it = asn_to_index.find(prov_asn);
            if (it == asn_to_index.end()) continue;
            uint32_t pidx = it->second;
            uint32_t desired = r + 1;
            if (nodes[pidx].propagation_rank == UNASSIGNED || nodes[pidx].propagation_rank > desired) {
                nodes[pidx].propagation_rank = desired;
                q.push(pidx);
            }
        }
    }

    // Determine max rank to size output
    uint32_t max_rank = 0;
    bool any_assigned = false;
    for (size_t i = 0; i < n; ++i) {
        if (nodes[i].propagation_rank != UNASSIGNED) {
            any_assigned = true;
            if (nodes[i].propagation_rank > max_rank) max_rank = nodes[i].propagation_rank;
        }
    }

    if (!any_assigned) return {};

    std::vector<std::vector<uint32_t>> layers(max_rank + 1);
    for (size_t i = 0; i < n; ++i) {
        if (nodes[i].propagation_rank != UNASSIGNED) {
            layers[nodes[i].propagation_rank].push_back(nodes[i].ASN);
        }
    }

    return layers;
}
