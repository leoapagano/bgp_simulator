#include "as_network.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <fstream>
#include <sstream>
#include "announcement.h"
#include "bgp.h"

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

void ASNetwork::dumpInstalledRoutesCSV(const std::string &filePath) const {
    std::ofstream ofs(filePath);
    if (!ofs) throw std::runtime_error("Failed to open CSV file for writing: " + filePath);

    // Header
    ofs << "asn,prefix,as_path\n";

    // Dump entries in order by ASN starting from 1 and ascending.
    // Determine maximum ASN present so we can iterate from 1..max_asn
    uint32_t max_asn = 0;
    for (const AS &n : nodes) if (n.ASN > max_asn) max_asn = n.ASN;

    for (uint32_t asn = 1; asn <= max_asn; ++asn) {
        auto it = asn_to_index.find(asn);
        if (it == asn_to_index.end()) continue;
        const AS &node = nodes[it->second];
        if (!node.policy) continue;
        const BGP *bgp = dynamic_cast<const BGP*>(node.policy);
        if (!bgp) continue;

        {
            // collect prefixes and sort them so CSV rows are ordered by prefix
            std::vector<std::string> prefixes = bgp->listLocalPrefixes();
            std::sort(prefixes.begin(), prefixes.end());
            for (const auto &prefix : prefixes) {
                Announcement ann = bgp->getLocal(prefix);
                std::ostringstream pathss;
                pathss << '(';
                for (size_t i = 0; i < ann.as_path.size(); ++i) {
                    if (i) pathss << ", ";
                    pathss << ann.as_path[i];
                }
                if (ann.as_path.size() == 1) pathss << ",";
                pathss << ')';
                ofs << node.ASN << ',' << prefix << ",\"" << pathss.str() << "\"\n";
            }
        }
    }

    if (!ofs) throw std::runtime_error("Error while writing CSV file: " + filePath);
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

void ASNetwork::propagateAnnouncement(const Announcement &ann) {
    // If an announcement was provided, install it at its origin before
    // beginning propagation so that the UP phase has entries to send.
    uint32_t origin_asn = 0;
    if (!ann.as_path.empty()) origin_asn = ann.as_path.front();
    else origin_asn = ann.next_hop;
    if (origin_asn != 0) {
        auto oit = asn_to_index.find(origin_asn);
        if (oit != asn_to_index.end()) {
            AS &origin = nodes[oit->second];
            if (!origin.policy) origin.policy = new BGP();
            Announcement local = ann;
            local.received_from = ReceivedFrom::ORIGIN;
            local.next_hop = origin_asn;
            local.as_path.clear();
            local.as_path.push_back(origin_asn);
            BGP *bgp = dynamic_cast<BGP*>(origin.policy);
            if (bgp) bgp->installLocal(local);
        }
    }

    // Follow prescribed three-phase propagation: up -> across (one hop) -> down
    auto layers = computePropagationRanks();
    if (layers.empty()) return;

    // Helper to determine relationship when sending from `sender` to `neighbor_asn`.
    auto relationForSend = [&](const AS &sender, uint32_t neighbor_asn) -> ReceivedFrom {
        // When `sender` advertises to `neighbor_asn`, the neighbor receives
        // the route and its relationship is the inverse of how `sender`
        // stored the neighbor: if `neighbor_asn` is listed in
        // `sender.providers` then the neighbor is a provider of `sender`,
        // so the neighbor receives the route from a CUSTOMER.
        if (std::find(sender.providers.begin(), sender.providers.end(), neighbor_asn) != sender.providers.end())
            return ReceivedFrom::CUSTOMER;
        // Conversely, if `neighbor_asn` is in `sender.customers`, the
        // neighbor is a customer and thus receives the route from a PROVIDER.
        if (std::find(sender.customers.begin(), sender.customers.end(), neighbor_asn) != sender.customers.end())
            return ReceivedFrom::PROVIDER;
        if (std::find(sender.peers.begin(), sender.peers.end(), neighbor_asn) != sender.peers.end())
            return ReceivedFrom::PEER;
        return ReceivedFrom::UNKNOWN;
    };

    // --- UPWARD PROPAGATION ---
    uint32_t max_rank = static_cast<uint32_t>(layers.size() - 1);
    for (uint32_t r = 0; r <= max_rank; ++r) {
        // 1) Send local RIB announcements from rank r up to providers
        for (uint32_t asn : layers[r]) {
            uint32_t idx = asn_to_index[asn];
            AS &node = nodes[idx];
            if (!node.policy) continue;
            BGP *bgp = dynamic_cast<BGP*>(node.policy);
            if (!bgp) continue;
            for (auto &prefix : bgp->listLocalPrefixes()) {
                Announcement out = bgp->getLocal(prefix);
                // set next_hop to sender
                out.next_hop = node.ASN;
                ReceivedFrom learned_via = out.received_from;
                // send to providers
                for (uint32_t prov_asn : node.providers) {
                    auto it = asn_to_index.find(prov_asn);
                    if (it == asn_to_index.end()) continue;
                    AS &prov = nodes[it->second];
                    if (!prov.policy) prov.policy = new BGP();
                    Announcement copy = out;
                    ReceivedFrom neighbor_rel = relationForSend(node, prov_asn);
                    copy.received_from = neighbor_rel;
                    copy.next_hop = node.ASN;
                    // Export policy: do not send routes learned from a peer or
                    // provider to non-customers. Only routes learned from a
                    // customer (or originated locally) are exported to
                    // providers/peers.
                    if ((learned_via == ReceivedFrom::PEER || learned_via == ReceivedFrom::PROVIDER) &&
                        (std::find(node.customers.begin(), node.customers.end(), prov_asn) == node.customers.end())) {
                        continue;
                    }
                    // Do not advertise to a neighbor that is already present
                    // in the AS-PATH (prevents creating AS-PATH loops).
                    if (std::find(copy.as_path.begin(), copy.as_path.end(), prov.ASN) != copy.as_path.end()) continue;
                    prov.policy->receiveAnnouncement(copy);
                }
            }
        }

        // 2) Move to next rank (r+1) and process their received queues (if any)
        if (r + 1 <= max_rank) {
            uint32_t proc_rank = r + 1;
            for (uint32_t asn : layers[proc_rank]) {
                uint32_t idx = asn_to_index[asn];
                AS &node = nodes[idx];
                if (!node.policy) continue;
                BGP *bgp = dynamic_cast<BGP*>(node.policy);
                if (!bgp) continue;

                // Process and install all received announcements at this AS,
                // with the AS prepended and next_hop set inside BGP method.
                bgp->processAndInstallAll(node.ASN);

                // After installing, send installed prefixes further up to providers
                for (auto &prefix : bgp->listLocalPrefixes()) {
                    Announcement out = bgp->getLocal(prefix);
                    out.next_hop = node.ASN;
                    ReceivedFrom learned_via = out.received_from;
                    for (uint32_t prov_asn : node.providers) {
                        auto it = asn_to_index.find(prov_asn);
                        if (it == asn_to_index.end()) continue;
                        AS &prov = nodes[it->second];
                        if (!prov.policy) prov.policy = new BGP();
                        Announcement copy = out;
                        ReceivedFrom neighbor_rel = relationForSend(node, prov_asn);
                        copy.received_from = neighbor_rel;
                        copy.next_hop = node.ASN;
                        if ((learned_via == ReceivedFrom::PEER || learned_via == ReceivedFrom::PROVIDER) &&
                            (std::find(node.customers.begin(), node.customers.end(), prov_asn) == node.customers.end())) {
                            continue;
                        }
                        if (std::find(copy.as_path.begin(), copy.as_path.end(), prov.ASN) != copy.as_path.end()) continue;
                        prov.policy->receiveAnnouncement(copy);
                    }
                }
            }
        }
    }

    // --- ACROSS (PEER) PROPAGATION: one hop only ---
    // 1) All ASes send their local_rib prefixes to peers
    for (const AS &node : nodes) {
        if (!node.policy) continue;
        BGP *bgp = dynamic_cast<BGP*>(node.policy);
        if (!bgp) continue;
        for (auto &prefix : bgp->listLocalPrefixes()) {
            Announcement out = bgp->getLocal(prefix);
            out.next_hop = node.ASN;
            ReceivedFrom learned_via = out.received_from;
            for (uint32_t peer_asn : node.peers) {
                auto it = asn_to_index.find(peer_asn);
                if (it == asn_to_index.end()) continue;
                AS &peer = nodes[it->second];
                if (!peer.policy) peer.policy = new BGP();
                        Announcement copy = out;
                        ReceivedFrom neighbor_rel = relationForSend(node, peer_asn);
                        copy.received_from = neighbor_rel;
                        copy.next_hop = node.ASN;
                        // Export rules: do not export routes learned from a peer
                        // or provider to peers (only to customers allowed).
                        if ((learned_via == ReceivedFrom::PEER || learned_via == ReceivedFrom::PROVIDER) &&
                            (std::find(node.customers.begin(), node.customers.end(), peer_asn) == node.customers.end())) {
                            continue;
                        }
                        if (std::find(copy.as_path.begin(), copy.as_path.end(), peer_asn) != copy.as_path.end()) continue;
                        peer.policy->receiveAnnouncement(copy);
            }
        }
    }

    // 2) After everyone has sent to peers, all ASes process their received queues
    for (AS &node : nodes) {
        if (!node.policy) continue;
        BGP *bgp = dynamic_cast<BGP*>(node.policy);
        if (!bgp) continue;
        bgp->processAndInstallAll(node.ASN);
    }

    // --- DOWNWARD PROPAGATION ---
    for (int r = static_cast<int>(max_rank); r >= 0; --r) {
        // 1) Send from rank r down to customers
        for (uint32_t asn : layers[r]) {
            uint32_t idx = asn_to_index[asn];
            AS &node = nodes[idx];
            if (!node.policy) continue;
            BGP *bgp = dynamic_cast<BGP*>(node.policy);
            if (!bgp) continue;
            for (auto &prefix : bgp->listLocalPrefixes()) {
                Announcement out = bgp->getLocal(prefix);
                out.next_hop = node.ASN;
                for (uint32_t cust_asn : node.customers) {
                    auto it = asn_to_index.find(cust_asn);
                    if (it == asn_to_index.end()) continue;
                    AS &cust = nodes[it->second];
                    if (!cust.policy) cust.policy = new BGP();
                    Announcement copy = out;
                    copy.received_from = relationForSend(node, cust_asn);
                    copy.next_hop = node.ASN;
                    // Sending to customers is always allowed (customers import
                    // routes from providers/peers/customers), but still avoid
                    // advertising to ASNs already in the path.
                    if (std::find(copy.as_path.begin(), copy.as_path.end(), cust_asn) != copy.as_path.end()) continue;
                    cust.policy->receiveAnnouncement(copy);
                }
            }
        }

        // 2) Process next lower rank (r-1) received queues and install
        if (r - 1 >= 0) {
            int proc_rank = r - 1;
            for (uint32_t asn : layers[proc_rank]) {
                uint32_t idx = asn_to_index[asn];
                AS &node = nodes[idx];
                if (!node.policy) continue;
                BGP *bgp = dynamic_cast<BGP*>(node.policy);
                if (!bgp) continue;
                bgp->processAndInstallAll(node.ASN);
                // after processing, these installed announcements will be
                // sent in the next iteration when that rank's send phase runs
            }
        }
    }
}
