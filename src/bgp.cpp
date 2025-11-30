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

void BGP::processAndInstallAll(uint32_t my_asn) {
    // For each prefix with candidates, create stored announcements by
    // prepending `my_asn` to the AS-PATH, setting next_hop to `my_asn`, and
    // writing into local_rib. After processing, clear the received queue.
    for (auto &kv : received_queue) {
        const std::string &prefix = kv.first;
        std::vector<Announcement> &candidates = kv.second;
        if (candidates.empty()) continue;

        // For this simplified model we ignore selection conflicts and just
        // take the first candidate. Create a stored announcement with the
        // requested transformations.
        Announcement chosen = candidates.front();

        // Prepend my_asn to AS-PATH
        std::vector<uint32_t> new_path;
        new_path.push_back(my_asn);
        new_path.insert(new_path.end(), chosen.as_path.begin(), chosen.as_path.end());
        chosen.as_path = std::move(new_path);

        // Set next_hop to this AS (we are storing it)
        chosen.next_hop = my_asn;

        // Install into local RIB (ignore conflicts)
        local_rib[prefix] = chosen;

        // Clear candidates for this prefix
        candidates.clear();
    }
}

bool BGP::hasLocal(const std::string &prefix) const {
    return local_rib.find(prefix) != local_rib.end();
}

Announcement BGP::getLocal(const std::string &prefix) const {
    auto it = local_rib.find(prefix);
    if (it == local_rib.end()) throw std::out_of_range("prefix not in local RIB");
    return it->second;
}

std::vector<std::string> BGP::listLocalPrefixes() const {
    std::vector<std::string> out;
    out.reserve(local_rib.size());
    for (const auto &kv : local_rib) out.push_back(kv.first);
    return out;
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
