#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <unordered_map>
#include <unordered_set>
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
    if (ann.rov_invalid && rov_enabled) {
        // debug logging (skip due to ROV)
        if (DEBUG) {
            std::cout << "AS " << ASN << " dropped ROV announcement: " << ann.toString() << std::endl;
        }
    } else {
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
}

std::string ASNetwork::to_string() const {
    std::ostringstream out;

    for (const auto& pair : nodes) {
        out << "ASN " << pair.first << ":" << std::endl;
        out << pair.second.to_string();
    }

    return out.str();
}

std::string ASNetwork::to_csv() const {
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
                out << ",";
            }
            out << ")\"\n";
        }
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

std::vector<std::vector<uint32_t>> ASNetwork::flatten() const {
    // Step 1: Initial rank assignment using only
    // customer -> provider relationships
    std::unordered_map<uint32_t, int> rank;  
    rank.reserve(nodes.size());

    // Initialize all AS ranks to -1 (unassigned)
    for (const auto &p : nodes) {
        rank[p.first] = -1;
    }

    // Queue for BFS on provider chain
    std::queue<uint32_t> q;

    // 1a. Start with all ASes that have NO customers -> rank 0
    for (const auto &p : nodes) {
        const AS &as = p.second;
        if (as.customers.empty()) {
            rank[as.ASN] = 0;
            q.push(as.ASN);
        }
    }

    // 1b. BFS upward through providers
    while (!q.empty()) {
        uint32_t cur = q.front();
        q.pop();

        int curRank = rank[cur];

        // For each provider of cur, assign rank if lower than desired
        for (uint32_t prov : nodes.at(cur).providers) {
            if (rank[prov] < curRank + 1) {
                rank[prov] = curRank + 1;
                q.push(prov);
            }
        }
    }

    // Step 2: Peer-rank equalization
    // Peers must share the same final rank.
    // For each peer connected-component, lift all
    // members to the maximum rank found in that CC.
    std::unordered_set<uint32_t> visited;
    visited.reserve(nodes.size());

    for (const auto &p : nodes) {
        uint32_t start = p.first;
        if (visited.count(start)) continue;

        // BFS/DFS to gather the peer-connected component
        std::queue<uint32_t> q2;
        q2.push(start);

        std::vector<uint32_t> component;
        int maxRank = rank[start];

        while (!q2.empty()) {
            uint32_t cur = q2.front();
            q2.pop();

            if (!visited.insert(cur).second)
                continue;

            component.push_back(cur);
            maxRank = std::max(maxRank, rank[cur]);

            // Traverse peer edges only
            for (uint32_t peer : nodes.at(cur).peers) {
                if (!visited.count(peer)) {
                    q2.push(peer);
                }
            }
        }

        // Elevate all nodes in this peer-component to maxRank
        for (uint32_t asn : component) {
            rank[asn] = maxRank;
        }
    }

    // Step 3: Build vector<vector<uint32_t>> result
    int maxRank = -1;
    for (const auto &p : rank) {
        maxRank = std::max(maxRank, p.second);
    }
    std::vector<std::vector<uint32_t>> result(maxRank + 1);
    for (const auto &p : rank) {
        uint32_t asn = p.first;
        int r = p.second;
        if (r >= 0) {
            result[r].push_back(asn);
        }
    }
    
    // Remove unnecessary ranks
    result.erase(
        std::remove_if(
            result.begin(),
            result.end(),
            [](const std::vector<uint32_t>& v) { return v.empty(); }
        ),
        result.end()
    );

    return result;
}

void ASNetwork::propagate(const std::vector<std::vector<uint32_t>> flattened) {
    // Helper: Convert ReceivedFrom enum to priority (higher = better)
    // CUSTOMER > PEER > PROVIDER, and ORIGIN is treated like CUSTOMER (best)
    auto relationshipPriority = [](ReceivedFrom rf) -> int {
        switch (rf) {
            case ReceivedFrom::ORIGIN:   return 3;  // Treat origin as best (like customer)
            case ReceivedFrom::CUSTOMER: return 2;
            case ReceivedFrom::PEER:     return 1;
            case ReceivedFrom::PROVIDER: return 0;
            default:                     return -1;
        }
    };

    // Helper: Compare two announcements for the same prefix
    // Returns true if `candidate` is better than `existing`
    auto isBetterAnnouncement = [&](const Announcement& candidate, const Announcement& existing) -> bool {
        // (a) Prefer relationships: CUSTOMER > PEER > PROVIDER
        int candPri = relationshipPriority(candidate.received_from);
        int existPri = relationshipPriority(existing.received_from);
        if (candPri != existPri) {
            return candPri > existPri;
        }
        // (b) If equal, prefer shorter AS path
        if (candidate.as_path.size() != existing.as_path.size()) {
            return candidate.as_path.size() < existing.as_path.size();
        }
        // (c) If equal, prefer lowest next_hop ASN
        return candidate.next_hop < existing.next_hop;
    };

    // Helper: Process an AS's received_queue and update its local_RIB
    auto processReceivedQueue = [&](AS& as) {
        for (const Announcement& incoming : as.received_queue) {
            // Create new announcement: prepend current ASN to path, set next_hop
            Announcement processed = Announcement(incoming, as.ASN);
            // received_from is already set by the sender

            if (DEBUG) {
                std::cout << "[PROCESS] AS " << as.ASN << " processing prefix " 
                          << processed.prefix << " from next_hop " << incoming.next_hop
                          << " (received via ";
                switch (processed.received_from) {
                    case ReceivedFrom::CUSTOMER: std::cout << "CUSTOMER"; break;
                    case ReceivedFrom::PEER:     std::cout << "PEER"; break;
                    case ReceivedFrom::PROVIDER: std::cout << "PROVIDER"; break;
                    default:                     std::cout << "ORIGIN"; break;
                }
                std::cout << ")" << std::endl;
            }

            // Check if prefix already exists in local_RIB
            auto it = as.local_RIB.find(processed.prefix);
            if (it == as.local_RIB.end()) {
                // Prefix not present, store it
                if (DEBUG) {
                    std::cout << "[PROCESS] AS " << as.ASN << " storing new prefix " 
                              << processed.prefix << std::endl;
                }
                as.local_RIB.insert({processed.prefix, std::move(processed)});
            } else {
                // Prefix present, apply conflict resolution
                if (isBetterAnnouncement(processed, it->second)) {
                    if (DEBUG) {
                        std::cout << "[PROCESS] AS " << as.ASN << " replacing prefix " 
                                  << processed.prefix << " (better route found)" << std::endl;
                    }
                    it->second = std::move(processed);
                } else {
                    if (DEBUG) {
                        std::cout << "[PROCESS] AS " << as.ASN << " discarding prefix " 
                                  << processed.prefix << " (existing route is better)" << std::endl;
                    }
                }
            }
        }
        // Clear the queue after processing
        as.received_queue.clear();
    };

    // Helper: Send announcement to a neighbor's received_queue
    auto sendAnnouncement = [&](const Announcement& ann, uint32_t sender_asn, uint32_t receiver_asn, 
                                ReceivedFrom relationship, const std::string& phase) {
        auto receiver_it = nodes.find(receiver_asn);
        if (receiver_it == nodes.end()) return;

        // Create a copy with the appropriate relationship
        Announcement copy = ann;
        copy.received_from = relationship;
        copy.next_hop = sender_asn;  // The sender is the next_hop for the receiver

        if (DEBUG) {
            std::cout << "[SEND " << phase << "] AS " << sender_asn << " -> AS " << receiver_asn
                      << " prefix " << ann.prefix << " (";
            switch (relationship) {
                case ReceivedFrom::CUSTOMER: std::cout << "FROM_CUSTOMER"; break;
                case ReceivedFrom::PEER:     std::cout << "FROM_PEER"; break;
                case ReceivedFrom::PROVIDER: std::cout << "FROM_PROVIDER"; break;
                default:                     std::cout << "ORIGIN"; break;
            }
            std::cout << ")" << std::endl;
        }

        receiver_it->second.received_queue.push_back(std::move(copy));
    };

    // =========================================================================
    // PHASE 1: Propagate UP (customer -> provider)
    // Process ranks from lowest (0) to highest
    // =========================================================================
    if (DEBUG) {
        std::cout << "\n========== PHASE 1: Propagate UP (customer -> provider) ==========" << std::endl;
    }

    for (size_t rank = 0; rank < flattened.size(); ++rank) {
        if (DEBUG) {
            std::cout << "\n--- Phase 1: Processing rank " << rank << " (" 
                      << flattened[rank].size() << " ASes) ---" << std::endl;
        }

        // Process received_queue for all ASes at this rank
        for (uint32_t asn : flattened[rank]) {
            auto it = nodes.find(asn);
            if (it == nodes.end()) continue;
            AS& as = it->second;

            processReceivedQueue(as);
        }

        // Send all local_RIB announcements to providers
        for (uint32_t asn : flattened[rank]) {
            auto it = nodes.find(asn);
            if (it == nodes.end()) continue;
            AS& as = it->second;

            for (const auto& [prefix, ann] : as.local_RIB) {
                for (uint32_t provider_asn : as.providers) {
                    // When customer sends to provider, provider receives FROM_CUSTOMER
                    sendAnnouncement(ann, asn, provider_asn, ReceivedFrom::CUSTOMER, "PHASE1");
                }
            }
        }
    }

    // =========================================================================
    // PHASE 2: Propagate ACROSS (peer -> peer, one hop only)
    // Ignore ranks - do all ASes at once
    // =========================================================================
    if (DEBUG) {
        std::cout << "\n========== PHASE 2: Propagate ACROSS (peer -> peer) ==========" << std::endl;
    }

    // First: Send all local_RIB announcements to all peers
    for (auto& [asn, as] : nodes) {
        for (const auto& [prefix, ann] : as.local_RIB) {
            for (uint32_t peer_asn : as.peers) {
                // When peer sends to peer, receiver gets FROM_PEER
                sendAnnouncement(ann, asn, peer_asn, ReceivedFrom::PEER, "PHASE2");
            }
        }
    }

    // Second: Process received_queue for all ASes
    for (auto& [asn, as] : nodes) {
        processReceivedQueue(as);
    }

    // =========================================================================
    // PHASE 3: Propagate DOWN (provider -> customer)
    // Process ranks from highest to lowest
    // =========================================================================
    if (DEBUG) {
        std::cout << "\n========== PHASE 3: Propagate DOWN (provider -> customer) ==========" << std::endl;
    }

    for (int rank = static_cast<int>(flattened.size()) - 1; rank >= 0; --rank) {
        if (DEBUG) {
            std::cout << "\n--- Phase 3: Processing rank " << rank << " (" 
                      << flattened[rank].size() << " ASes) ---" << std::endl;
        }

        // Process received_queue for all ASes at this rank
        for (uint32_t asn : flattened[rank]) {
            auto it = nodes.find(asn);
            if (it == nodes.end()) continue;
            AS& as = it->second;

            processReceivedQueue(as);
        }

        // Send all local_RIB announcements to customers
        for (uint32_t asn : flattened[rank]) {
            auto it = nodes.find(asn);
            if (it == nodes.end()) continue;
            AS& as = it->second;

            for (const auto& [prefix, ann] : as.local_RIB) {
                for (uint32_t customer_asn : as.customers) {
                    // When provider sends to customer, customer receives FROM_PROVIDER
                    sendAnnouncement(ann, asn, customer_asn, ReceivedFrom::PROVIDER, "PHASE3");
                }
            }
        }
    }

    // Final pass: process any remaining items in queues (for rank 0 in phase 3)
    // Note: In phase 3, rank 0 ASes receive from their providers but don't send down further
    // The queue should already be cleared by processReceivedQueue, but this ensures completeness
    for (auto& [asn, as] : nodes) {
        if (!as.received_queue.empty()) {
            processReceivedQueue(as);
        }
    }

    if (DEBUG) {
        std::cout << "\n========== Propagation complete ==========" << std::endl;
    }
}