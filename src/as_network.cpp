#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <fstream>
#include <sstream>

#include "announcement.h"
#include "as_network.h"

// The rest of this file has been gutted and will be reimplemented shortly.

void ASNetwork::addAS(uint32_t asn) {
    if (asn_to_index.find(asn) != asn_to_index.end()) return;
    uint32_t idx = static_cast<uint32_t>(nodes.size());
    AS entry;
    entry.ASN = asn;
    nodes.push_back(std::move(entry));
    asn_to_index[asn] = idx;
}

std::string ASNetwork::dumpInstalledRoutesCSV() const {
    std::string out;
    // Write header
    out += "asn,prefix,as_path\n";
    // For now this does nothing else
    // TODO: finish this
    return out;
}

bool ASNetwork::addProviderCustomer(uint32_t provider_asn, uint32_t customer_asn) {
    // ensure nodes exist
    addAS(provider_asn);
    addAS(customer_asn);
    uint32_t pidx = asn_to_index[provider_asn];
    uint32_t cidx = asn_to_index[customer_asn];

    // Avoid duplicate entries (store ASNs in lists)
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

void ASNetwork::propagateAnnouncement(const Announcement &ann) {
    // TODO
    return;
}