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
    if (nodes.find(asn) != nodes.end()) return;
    AS entry;
    nodes[asn] = std::move(entry);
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

    // Avoid duplicate entries (store ASNs in lists)
    auto &prov_customers = nodes[provider_asn].customers;
    if (std::find(prov_customers.begin(), prov_customers.end(), customer_asn) == prov_customers.end()) {
        prov_customers.push_back(customer_asn);
    }

    auto &cust_providers = nodes[customer_asn].providers;
    if (std::find(cust_providers.begin(), cust_providers.end(), provider_asn) == cust_providers.end()) {
        cust_providers.push_back(provider_asn);
    }

    return true;
}

void ASNetwork::addPeer(uint32_t a, uint32_t b) {
    addAS(a);
    addAS(b);

    auto &apeers = nodes[a].peers;
    if (std::find(apeers.begin(), apeers.end(), b) == apeers.end()) apeers.push_back(b);

    auto &bpeers = nodes[b].peers;
    if (std::find(bpeers.begin(), bpeers.end(), a) == bpeers.end()) bpeers.push_back(a);
}

bool ASNetwork::graphHasProviderCustomerCycle() const {
    // Detect cycles in provider->customer edges using DFS
    enum State : uint8_t { UNVISITED = 0, VISITING = 1, VISITED = 2 };
    std::unordered_map<uint32_t, uint8_t> state;
    for (const auto &[asn, as] : nodes) {
        state[asn] = UNVISITED;
    }

    std::function<bool(uint32_t)> dfs = [&](uint32_t asn) -> bool {
        state[asn] = VISITING;
        auto it = nodes.find(asn);
        if (it == nodes.end()) return false;
        for (uint32_t cust_asn : it->second.customers) {
            auto cust_it = nodes.find(cust_asn);
            if (cust_it == nodes.end()) continue;
            if (state[cust_asn] == VISITING) return true; // back-edge -> cycle
            if (state[cust_asn] == UNVISITED) {
                if (dfs(cust_asn)) return true;
            }
        }
        state[asn] = VISITED;
        return false;
    };

    for (const auto &[asn, as] : nodes) {
        if (state[asn] == UNVISITED) {
            if (dfs(asn)) return true;
        }
    }
    return false;
}

void ASNetwork::propagateAnnouncement(const Announcement &ann) {
    // TODO
    return;
}