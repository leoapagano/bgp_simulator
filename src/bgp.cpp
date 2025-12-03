#include "bgp.h"
#include <algorithm>
#include <stdexcept>

void BGP::receiveAnnouncement(const Announcement &ann) {
    // Append to the received queue for the prefix.
    received_queue[ann.prefix].push_back(ann);
}

void ROV::receiveAnnouncement(const Announcement &ann) {
    // If the announcement is marked as invalid according to origin validation,
    // drop it silently (do not enqueue, install, or propagate).
    if (ann.rov_invalid) {
        return;
    }
    // Otherwise, behave like vanilla BGP.
    BGP::receiveAnnouncement(ann);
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
            // Compare current and candidate using full selection rules:
            // 1) Relationship: ORIGIN > CUSTOMER > PEER > PROVIDER > UNKNOWN
            // 2) Shorter AS-PATH
            // 3) Lower next_hop ASN
            const Announcement &cur = it->second;
            auto relRank = [](ReceivedFrom r) -> int {
                switch (r) {
                    case ReceivedFrom::ORIGIN: return 4;
                    case ReceivedFrom::CUSTOMER: return 3;
                    case ReceivedFrom::PEER: return 2;
                    case ReceivedFrom::PROVIDER: return 1;
                    default: return 0;
                }
            };

            bool bestIsBetter = false;
            // Implicit withdrawal/update: if the new best candidate comes from
            // the same neighbor as the current route, we must update (replace) it.
            // The current route's as_path[1] is the neighbor ASN (as_path[0] is my_asn).
            if (cur.as_path.size() >= 2 && cur.as_path[1] == best.next_hop) {
                bestIsBetter = true;
            } else {
                int bestRel = relRank(best.received_from);
                int curRel = relRank(cur.received_from);
                if (bestRel != curRel) {
                    bestIsBetter = bestRel > curRel;
                } else if (best.as_path.size() != cur.as_path.size()) {
                    bestIsBetter = best.as_path.size() < cur.as_path.size();
                } else {
                    bestIsBetter = best.next_hop < cur.next_hop;
                }
            }

            if (bestIsBetter) {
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

        // Select the best candidate according to selection rules, but
        // ignore any candidate whose AS-PATH already contains `my_asn`.
        // This prevents forming AS-PATH loops by re-installing routes
        // that were learned via this AS.
        int best_idx = -1;
        auto relRank = [](ReceivedFrom r) -> int {
            switch (r) {
                case ReceivedFrom::ORIGIN: return 4;
                case ReceivedFrom::CUSTOMER: return 3;
                case ReceivedFrom::PEER: return 2;
                case ReceivedFrom::PROVIDER: return 1;
                default: return 0;
            }
        };

        auto isBetter = [&](const Announcement &a, const Announcement &b) {
            int ra = relRank(a.received_from);
            int rb = relRank(b.received_from);
            if (ra != rb) return ra > rb;
            if (a.as_path.size() != b.as_path.size()) return a.as_path.size() < b.as_path.size();
            return a.next_hop < b.next_hop;
        };

        for (size_t i = 0; i < candidates.size(); ++i) {
            const Announcement &cand = candidates[i];
            // skip candidates that would create a loop
            if (std::find(cand.as_path.begin(), cand.as_path.end(), my_asn) != cand.as_path.end()) continue;
            if (best_idx == -1 || isBetter(cand, candidates[best_idx])) best_idx = static_cast<int>(i);
        }

        if (best_idx == -1) {
            // No valid candidate (all would form loops) -> skip
            candidates.clear();
            continue;
        }

        Announcement chosen = candidates[best_idx];

        // Before installing, compare chosen candidate (without the local prepend)
        // against any existing installed route and only install if better.
        bool shouldInstall = true;

        auto it = local_rib.find(prefix);
        if (it != local_rib.end()) {
            const Announcement &cur = it->second;
            const Announcement &bestCand = candidates[best_idx];

            if (cur.as_path.size() >= 2 && cur.as_path[1] == bestCand.next_hop) {
                shouldInstall = true;
            } else {
                int bestRel = relRank(bestCand.received_from);
                int curRel = relRank(cur.received_from);
                if (bestRel != curRel) {
                    shouldInstall = bestRel > curRel;
                } else if (bestCand.as_path.size() != cur.as_path.size()) {
                    shouldInstall = bestCand.as_path.size() < cur.as_path.size();
                } else {
                    shouldInstall = bestCand.next_hop < cur.next_hop;
                }
            }
        }

        if (shouldInstall) {
            // Prepend my_asn to AS-PATH
            std::vector<uint32_t> new_path;
            new_path.push_back(my_asn);
            new_path.insert(new_path.end(), chosen.as_path.begin(), chosen.as_path.end());
            chosen.as_path = std::move(new_path);

            // Set next_hop to this AS (we are storing it)
            chosen.next_hop = my_asn;

            // Install into local RIB
            local_rib[prefix] = chosen;
        }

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
    // Selection order:
    // 1) Relationship: ORIGIN > CUSTOMER > PEER > PROVIDER > UNKNOWN
    // 2) Shorter AS-PATH
    // 3) Lower next_hop ASN
    auto relRank = [](ReceivedFrom r) -> int {
        switch (r) {
            case ReceivedFrom::ORIGIN: return 4;
            case ReceivedFrom::CUSTOMER: return 3;
            case ReceivedFrom::PEER: return 2;
            case ReceivedFrom::PROVIDER: return 1;
            default: return 0;
        }
    };

    int best = 0;

    for (size_t i = 1; i < candidates.size(); ++i) {
        const Announcement &a = candidates[i];
        const Announcement &b = candidates[best];
        int ra = relRank(a.received_from);
        int rb = relRank(b.received_from);
        if (ra != rb) {
            if (ra > rb) best = static_cast<int>(i);
            continue;
        }
        if (a.as_path.size() != b.as_path.size()) {
            if (a.as_path.size() < b.as_path.size()) best = static_cast<int>(i);
            continue;
        }
        if (a.next_hop < b.next_hop) best = static_cast<int>(i);
    }
    return best;
}
