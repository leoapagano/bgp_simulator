#include <algorithm>
#include <cctype>
#include <charconv>
#include <exception>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>
#include <fstream>

#include "as_network.h"
#include "caida_dl.h"
#include "string_utils.h"
#include "announcement.h"
#include "bgp.h"

// Edges are temporary objects which are passed to parseSequence().
// The values stored here are used to aid in building the AS Network.
struct Edge {
    uint32_t a;
    uint32_t b;
    int type;
};

// Parse a single sequence of the form "int|int|int|string" into an Edge.
// Parameters:
//  - seq: input token expected to be four pipe-separated fields
//  - out: output Edge to populate on success
//  - err: output error message set on failure
// Returns:
//  - true on success, false on failure (and sets `err`)
static bool parseSequence(const std::string &seq, Edge &out, std::string &err) {
    auto parts = split(seq, '|');
    if (parts.size() != 4) {
        err = "expected 4 fields separated by '|' in sequence '" + seq + "'";
        return false;
    }
    for (auto &p : parts) p = strip(p);
    // Parse integers using the shared helper parseToInt() from string_utils
	
    int a, b, type;
    if (!parseToInt(parts[0], a)) {
        err = "first field is not a valid integer in sequence '" + seq + "'";
        return false;
    }
    if (!parseToInt(parts[1], b)) {
        err = "second field is not a valid integer in sequence '" + seq + "'";
        return false;
    }
    if (!parseToInt(parts[2], type)) {
        err = "third field is not a valid integer in sequence '" + seq + "'";
        return false;
    }
    // The third field represents relationship type and must be one of: -1, 0, 1
    if (!(type == -1 || type == 0 || type == 1)) {
        err = "third field must be one of -1, 0, or 1 in sequence '" + seq + "'";
        return false;
    }
    if (parts[3].empty()) {
        err = "fourth field (string) is empty in sequence '" + seq + "'";
        return false;
    }
    out.a = static_cast<uint32_t>(a);
	out.b = static_cast<uint32_t>(b);
	out.type = type;
    return true;
}

// Validate and parse an entire input line consisting of space-separated sequences.
// Parameters:
//  - line: single-line input containing space-separated sequences
//  - out: vector populated with parsed Edge objects on success
//  - err: output error message set on failure
// Returns:
//  - true if at least one valid sequence was parsed and all tokens are valid
static bool parseInputLine(const std::string &line, ASNetwork &as_network, std::string &err) {
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) {
        Edge e;
        if (!parseSequence(token, e, err)) {
            return false;
        }
		as_network.addAS(e.a);
		as_network.addAS(e.b);
		if (e.type == -1) {
			as_network.addProviderCustomer(e.a, e.b);
		} else if (e.type == 0) {
			as_network.addPeer(e.a, e.b);
		} else if (e.type == 1) {
			as_network.addProviderCustomer(e.b, e.a);
		} 
    }
    if (as_network.nodes.empty()) {
        err = "no sequences found in input";
        return false;
    }
    return true;
}

// Downloads the most recent ASN dataset published by CAIDA.
// Source: https://publicdata.caida.org/datasets/as-relationships/serial-2/
// Returns its contents as a C++ string of the form:
// "0|1|2|bgp 3|4|1|mlp,bgp" etc.
static std::string DownloadFromCAIDA() {
	// Determine latest CAIDA URL to fetch from
	std::string latest_url = get_latest_caida_serial2_url();
	std::cout << "Downloading latest CAIDA dataset from:\n\t" << latest_url << std::endl;
	
	// Fetch and return latest dataset
    return download_caida_dataset(latest_url);
}

// Print usage information to stdout.
// Parameters:
//  - prog: program name (typically argv[0]) used in usage text
static void printUsage(const char *prog) {
    std::cout << "Usage:\n"
              << "  " << prog << " --relationships <file> --announcements <file> [--rov-asns <file>] [--output <file>]\n"
              << "  " << prog << " -d|--download --announcements <file> [--rov-asns <file>] [--output <file>]\n\n"
              << "Options:\n"
              << "  --relationships <file>   Read relationships from file (required unless -d)\n"
              << "  -d, --download           Download latest CAIDA dataset (alternate to --relationships)\n"
              << "  --announcements <file>   CSV file with announcements (required)\n"
              << "  --rov-asns <file>        Optional CSV file with ROV ASN list\n"
              << "  -o, --output <file>      Output CSV file for RIBs (default: ribs.csv)\n\n"
              << "Relationships file format: each line is 'int|int|int|string' (example):\n"
              << "  1|11537|0|bgp\n"
              << "Announcements CSV format (header optional):\n"
              << "  seed_asn,prefix,rov_invalid\n"
              << "  1,10.0.0.0/24,False\n";
}

// Read the entire file into a string. Returns true on success.
static bool readFileToString(const std::string &path, std::string &out, std::string &err) {
    std::ifstream ifs(path);
    if (!ifs) {
        err = "failed to open file '" + path + "'";
        return false;
    }
    std::ostringstream oss;
    std::string line;
    bool first = true;
    while (std::getline(ifs, line)) {
        // remove surrounding whitespace and skip empty/comment lines
        std::string s = strip(line);
        if (s.empty()) continue;
        if (s.size() > 0 && s[0] == '#') continue;
        // preserve whitespace separation between tokens/lines
        if (!first) oss << ' ';
        first = false;
        oss << s;
    }
    out = oss.str();
    return true;
}

// Parse announcements CSV into a vector of Announcement objects.
static bool readAnnouncementsCSV(const std::string &path, std::vector<Announcement> &out, std::vector<uint32_t> &out_asns, std::string &err) {
    std::ifstream ifs(path);
    if (!ifs) {
        err = "failed to open announcements file '" + path + "'";
        return false;
    }
    std::string line;
    bool firstLine = true;
    while (std::getline(ifs, line)) {
        line = strip(line);
        if (line.empty()) continue;
        // Skip header if present
        if (firstLine) {
            firstLine = false;
            std::string lower = line;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c){ return std::tolower(c); });
            if (lower.find("seed_asn") != std::string::npos || lower.find("prefix") != std::string::npos) {
                continue;
            }
        }
        auto parts = split(line, ',');
        if (parts.size() < 3) {
            err = "invalid announcements CSV line: '" + line + "'";
            return false;
        }
        for (auto &p : parts) p = strip(p);
        int seed_asn = 0;
        if (!parseToInt(parts[0], seed_asn)) {
            err = "invalid ASN in announcements CSV: '" + parts[0] + "'";
            return false;
        }
        std::string prefix = parts[1];
        // Parse optional rov_invalid flag (third column). Accept True/False/1/0 (case-insensitive).
        bool rov_invalid = false;
        std::string val = parts[2];
        std::transform(val.begin(), val.end(), val.begin(), [](unsigned char c){ return std::tolower(c); });
        if (val == "true" || val == "1" || val == "t") rov_invalid = true;
        else rov_invalid = false;
        // choose address family by presence of ':'
        AddressFamily af = (prefix.find(':') != std::string::npos) ? AddressFamily::IPV6 : AddressFamily::IPV4;
        out.emplace_back(prefix, af, static_cast<uint32_t>(seed_asn), ReceivedFrom::ORIGIN, rov_invalid);
        out_asns.push_back(static_cast<uint32_t>(seed_asn));
    }
    if (out.empty()) {
        err = "no announcements found in '" + path + "'";
        return false;
    }
    return true;
}

// Read ROV ASN file (one ASN per line). Not used yet but parsed for future use.
static bool readROVASNsCSV(const std::string &path, std::vector<uint32_t> &out, std::string &err) {
    std::ifstream ifs(path);
    if (!ifs) {
        err = "failed to open ROV ASN file '" + path + "'";
        return false;
    }
    std::string line;
    while (std::getline(ifs, line)) {
        line = strip(line);
        if (line.empty()) continue;
        int asn = 0;
        if (!parseToInt(line, asn)) continue;
        out.push_back(static_cast<uint32_t>(asn));
    }
    return true;
}

// Program entry point: handles CLI flags, interactive input, and download mode.
// Recognized flags:
//  -d, --download		use the CAIDA download (DownloadFromCAIDA())
//  -i, --input <line>	parse the provided single-line input
//  (no args)			interactive mode; read exactly one line from stdin
int main(int argc, char **argv) {
    try {
        // Handle help flag immediately and exit
        if (argc == 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) {
            printUsage(argv[0]);
            return 0;
        }

        // Prepare variables used across modes
        std::string inputLine;
        bool useDownload = false;
        std::string relationshipsPath;
        std::string announcementsPath;
        std::string rovPath;
        std::string outputPath = "ribs.csv";

        // --- Parse command-line arguments ---
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "-d" || a == "--download") {
                useDownload = true;
            } else if (a == "--relationships") {
                if (i + 1 >= argc) {
                    std::cerr << "Error: missing argument for --relationships\n";
                    printUsage(argv[0]);
                    return 2;
                }
                relationshipsPath = argv[++i];
            } else if (a == "--announcements") {
                if (i + 1 >= argc) {
                    std::cerr << "Error: missing argument for --announcements\n";
                    printUsage(argv[0]);
                    return 2;
                }
                announcementsPath = argv[++i];
            } else if (a == "--rov-asns") {
                if (i + 1 >= argc) {
                    std::cerr << "Error: missing argument for --rov-asns\n";
                    printUsage(argv[0]);
                    return 2;
                }
                rovPath = argv[++i];
            } else if (a == "-o" || a == "--output") {
                if (i + 1 >= argc) {
                    std::cerr << "Error: missing argument for --output\n";
                    printUsage(argv[0]);
                    return 2;
                }
                outputPath = argv[++i];
            } else if (a == "--help" || a == "-h") {
                printUsage(argv[0]);
                return 0;
            } else {
                std::cerr << "Unknown option: " << a << "\n";
                printUsage(argv[0]);
                return 2;
            }
        }

        // Validate required flags
        if (!useDownload && relationshipsPath.empty()) {
            std::cerr << "Error: either --relationships <file> or -d/--download must be specified\n";
            printUsage(argv[0]);
            return 2;
        }
        if (announcementsPath.empty()) {
            std::cerr << "Error: --announcements <file> is required\n";
            printUsage(argv[0]);
            return 2;
        }

        // Load relationships (from file or download)
        if (useDownload) {
            inputLine = DownloadFromCAIDA();
            std::cout << "Downloaded input (length=" << inputLine.size() << ")\n";
        } else {
            std::string errf;
            if (!readFileToString(relationshipsPath, inputLine, errf)) {
                std::cerr << "Failed to read relationships file: " << errf << "\n";
                return 2;
            }
        }

        // --- Basic input presence check ---
        if (inputLine.empty() && !useDownload) {
            std::cerr << "Error: empty input.\n";
            return 4;
        }

        // --- Parse and validate input ---
        // We parse downloaded input as well so we can operate on `entries` and
        // print them. If downloaded input somehow fails validation, emit a
        // warning and fall back to printing the raw downloaded payload.
        ASNetwork as_network;
        std::string err;
        if (!parseInputLine(inputLine, as_network, err)) {
            if (useDownload) {
                std::cerr << "Warning: downloaded input failed validation: " << err << "\n";
            } else {
                std::cerr << "Input validation error: " << err << "\n";
                return 5;
            }
        }

        // --- Validate graph ---
		// Check for cycles if AS Network not empty
        if (!as_network.nodes.empty()) {
            std::cout << "AS Graph built successfully with " << as_network.nodes.size() << " nodes!\n";
			std::cout << "Validating AS Graph..." << std::endl;
			if (as_network.graphHasProviderCustomerCycle()) {
				throw std::runtime_error("Cycle found in newly built AS Graph. Aborting!");
			} else {
				std::cout << "No cycles found!" << std::endl;;
			}
        }

        // --- Load announcements CSV and propagate each announcement ---
        std::vector<Announcement> announcements;
        std::vector<uint32_t> announcement_asns;
        std::string a_err;
        if (!readAnnouncementsCSV(announcementsPath, announcements, announcement_asns, a_err)) {
            std::cerr << "Failed to read announcements: " << a_err << "\n";
            return 6;
        }

        // Ensure origin ASes exist and have a BGP policy
        for (uint32_t asn : announcement_asns) {
            as_network.addAS(asn);
            auto it = as_network.asn_to_index.find(asn);
            if (it != as_network.asn_to_index.end()) {
                uint32_t idx = it->second;
                AS &origin = as_network.nodes[idx];
                if (!origin.policy) origin.policy = new BGP();
            }
        }

        // Optional: read ROV ASNs file and enforce ROV policies on listed ASNs
        if (!rovPath.empty()) {
            std::vector<uint32_t> rov_asns;
            std::string rov_err;
            if (!readROVASNsCSV(rovPath, rov_asns, rov_err)) {
                std::cerr << "Warning: failed to read ROV ASNs file: " << rov_err << "\n";
            } else {
                std::cout << "Read " << rov_asns.size() << " ROV ASN entries. Enforcing ROV on those ASes.\n";
                // Ensure each listed ASN exists and assign an ROV policy
                for (uint32_t rasn : rov_asns) {
                    as_network.addAS(rasn);
                    auto it = as_network.asn_to_index.find(rasn);
                    if (it == as_network.asn_to_index.end()) continue;
                    uint32_t idx = it->second;
                    AS &node = as_network.nodes[idx];
                    // Replace any existing policy with an ROV instance
                    if (node.policy) delete node.policy;
                    node.policy = new ROV();
                }
            }
        }

        for (auto &ann : announcements) {
            std::cout << "Seeding announcement: " << ann.toString() << std::endl;
            as_network.propagateAnnouncement(ann);
            std::cout << "Done seeding!" << std::endl;
        }

        // Dump the installed AS routes to CSV for external analysis.
        try {
            as_network.dumpInstalledRoutesCSV(outputPath);
            std::cout << "CSV written to '" << outputPath << "'" << std::endl;
        } catch (const std::exception &ex) {
            std::cerr << "Failed to write CSV: " << ex.what() << std::endl;
        }

        return 0;
    } catch (const std::exception &ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n";
        return 100;
    }
}
