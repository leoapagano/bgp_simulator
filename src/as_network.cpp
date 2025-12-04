#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <fstream>
#include <iostream>
#include <sstream>

#include "announcement.h"
#include "as_network.h"
#include "debug.h"

// The rest of this file has been gutted and will be reimplemented shortly.

std::string AS::to_string() const {
    bool first;
    std::ostringstream out;

    // Providers
    out << "\tProviders: [";
    first = true;
    for (const uint32_t provider : providers) {
        if (first) {
            first = false;
        } else {
            out << ", ";
        }
        out << provider;
    }
    out << "]" << std::endl;

    // Customers
    out << "\tCustomers: [";
    first = true;
    for (const uint32_t customer : customers) {
        if (first) {
            first = false;
        } else {
            out << ", ";
        }
        out << customer;
    }
    out << "]" << std::endl;

    // Peers
    out << "\tPeers: [";
    first = true;
    for (const uint32_t peer : peers) {
        if (first) {
            first = false;
        } else {
            out << ", ";
        }
        out << peer;
    }
    out << "]" << std::endl;

    // ROV status
    if (rov_enabled) {
        out << "\tROV enabled" << std::endl;
    }

    return out.str();
}

void AS::store_announcement(const Announcement& ann) {
    // copy announcement
    Announcement clone = Announcement(ann, ASN);

    // debug logging (before move)
    if (DEBUG) {
        std::cout << "AS " << ASN << " stored announcement: " << clone.toString() << std::endl;
    }

    // store in local RIB
    local_RIB.insert_or_assign(clone.prefix, std::move(clone));

    // debug: print local RIB contents
    if (DEBUG) {
        std::cout << "Local RIB for AS " << ASN << ":" << std::endl;
        for (const auto& entry : local_RIB) {
            std::cout << "  " << entry.second.toString() << std::endl;
        }
    }
}

std::string ASNetwork::to_string() const {
    std::ostringstream out;

    for (const auto& pair : nodes) {
        out << "ASN " << pair.first << ":" << std::endl;
        out << pair.second.to_string();
    }

    return out.str();
}

void ASNetwork::addAS(uint32_t asn, bool rov_enabled) {
    if (nodes.find(asn) != nodes.end()) return;
    AS entry;
    entry.ASN = asn;
    entry.rov_enabled = rov_enabled;
    nodes[asn] = std::move(entry);
}

std::string ASNetwork::dumpInstalledRoutesCSV() const {
    bool first;
    std::ostringstream out;
    // Write header
    out << "asn,prefix,as_path" << std::endl;

    for (auto& pair : nodes) {
        for (auto& pair_inner : pair.second.local_RIB) {
            out << pair.second.ASN << ",";
            out << pair_inner.first << ",\"(";
            first = true;
            for (auto it = pair_inner.second.as_path.rbegin(); it != pair_inner.second.as_path.rend(); ++it) {
                if (first) {
                    first = false;
                } else {
                    out << ", ";
                }
                out << *it;
            }
            if (pair_inner.second.as_path.size() == 1) {
                out << ", ";
            }
            out << ")\"\n";
        }
    }

    return out.str();
}

bool ASNetwork::addProviderCustomer(uint32_t provider_asn, uint32_t customer_asn) {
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