#include "bgp.h"
#include <algorithm>
#include <stdexcept>

void BGP::receiveAnnouncement(const Announcement &ann) {
    // Append to the received queue for the prefix.
    received_queue[ann.prefix].push_back(ann);
}

void BGP::processReceived() {
    // For each prefix with candidates, select the best and install if better.
    for (auto &kv : received_queue) {
        const std::string &prefix = kv.first;
        std::vector<Announcement> &candidates = kv.second;
        if (candidates.empty()) continue;

        int best_idx = selectBestIndex(candidates);
        if (best_idx < 0) continue;

        const Announcement &best = candidates[best_idx];

        auto it = local_rib.find(prefix);
        if (it == local_rib.end()) {
            // No existing route, install new one
            local_rib.emplace(prefix, best);
        } else {
            // Compare current and candidate; simple rule: shorter AS-PATH wins
            const Announcement &cur = it->second;
            if (best.as_path.size() < cur.as_path.size()) {
                it->second = best;
            }
        }
        // Clear candidates for this prefix after processing
        candidates.clear();
    }
}

void BGP::installLocal(const Announcement &ann) {
    // Install or replace the local RIB entry for the prefix. This represents
    // an originated announcement (origin AS).
    local_rib[ann.prefix] = ann;
}

bool BGP::hasLocal(const std::string &prefix) const {
    return local_rib.find(prefix) != local_rib.end();
}

Announcement BGP::getLocal(const std::string &prefix) const {
    auto it = local_rib.find(prefix);
    if (it == local_rib.end()) throw std::out_of_range("prefix not in local RIB");
    return it->second;
}

int BGP::selectBestIndex(const std::vector<Announcement> &candidates) const {
    if (candidates.empty()) return -1;
    // Prefer shortest AS-PATH. Tie-breaker: lexicographically smaller next_hop ASN.
    int best = 0;
    for (size_t i = 1; i < candidates.size(); ++i) {
        const Announcement &a = candidates[i];
        const Announcement &b = candidates[best];
        if (a.as_path.size() < b.as_path.size()) {
            best = static_cast<int>(i);
        } else if (a.as_path.size() == b.as_path.size()) {
            if (a.next_hop < b.next_hop) best = static_cast<int>(i);
        }
    }
    return best;
}
