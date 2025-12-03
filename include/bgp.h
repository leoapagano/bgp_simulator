#pragma once

#include "announcement.h"
#include <string>
#include <unordered_map>
#include <vector>

// Abstract policy interface used by AS nodes to make route decisions.
class Policy {
public:
    virtual ~Policy() = default;

    // Receive an announcement into the policy's receive queue (do not
    // immediately select/install; leave that to process* calls).
    virtual void receiveAnnouncement(const Announcement &ann) = 0;

    // Process pending received announcements and update local RIB as needed.
    virtual void processReceived() = 0;

    // Install a local announcement into the local RIB (originating prefix).
    virtual void installLocal(const Announcement &ann) = 0;
};

// A simple BGP policy implementation. Each BGP instance maintains:
//  - `local_rib`: map from prefix -> selected Announcement (one per prefix)
//  - `received_queue`: map from prefix -> list of candidate Announcements
// Selection rule (simple): prefer the announcement with the shortest AS-PATH.
class BGP : public Policy {
public:
    BGP() = default;
    ~BGP() override = default;

    void receiveAnnouncement(const Announcement &ann) override;
    void processReceived() override;
    void installLocal(const Announcement &ann) override;

    // Process all received announcements by prepending `my_asn` to the AS-PATH,
    // setting the `next_hop` to `my_asn`, installing them into the local RIB,
    // and clearing the received queue. This implements the "store" action
    // during propagation rounds.
    void processAndInstallAll(uint32_t my_asn);

    // Return a list of prefixes currently installed in the local RIB.
    std::vector<std::string> listLocalPrefixes() const;

    // Query helpers
    bool hasLocal(const std::string &prefix) const;
    Announcement getLocal(const std::string &prefix) const;

private:
    std::unordered_map<std::string, Announcement> local_rib;
    std::unordered_map<std::string, std::vector<Announcement>> received_queue;

    // Select the best announcement among candidates for a prefix.
    // Returns index into vector (or -1 if none).
    int selectBestIndex(const std::vector<Announcement> &candidates) const;
};

// ROV-enabled policy: extends BGP by dropping any received announcement that
// is marked `rov_invalid == true`. This prevents installing or propagating
// invalid-origin announcements on ASes that perform ROV.
class ROV : public BGP {
public:
    ROV() = default;
    ~ROV() override = default;

    void receiveAnnouncement(const Announcement &ann) override;
};
