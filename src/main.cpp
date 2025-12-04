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
#include "string_utils.h"
#include "announcement.h"
#include "bgp.h"

// Edges are objects which are used to store the output of parseSequence().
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
// Does not return anything. Throws a runtime error on failure.
static void parseSequence(const std::string& seq, Edge& out) {
    // Prepare sequence
    auto parts = split(seq, '|');
    if (parts.size() != 4) {
        throw std::runtime_error("expected 4 fields separated by '|' in sequence '" + seq + "'");
    }
    for (auto &p : parts) p = strip(p);

    // Parse integers using the shared helper parseToInt() from string_utils
    int a, b, type;
    if (!parseToInt(parts[0], a)) {
        throw std::runtime_error("first field is not a valid integer in sequence '" + seq + "'");
    }
    if (!parseToInt(parts[1], b)) {
        throw std::runtime_error("second field is not a valid integer in sequence '" + seq + "'");
    }
    if (!parseToInt(parts[2], type)) {
        throw std::runtime_error("third field is not a valid integer in sequence '" + seq + "'");
    }
    // The third field represents relationship type and must be one of: -1, 0, 1
    if (!(type == -1 || type == 0 || type == 1)) {
        throw std::runtime_error("third field must be one of -1, 0, or 1 in sequence '" + seq + "'");
    }

    // Convert to uint32_t (conversion needed for AS Network)
    out.a = static_cast<uint32_t>(a);
	out.b = static_cast<uint32_t>(b);
	out.type = type;
}

// Validate and parse a list of relationships consisting of space-separated sequences.
// Note that if valid, the edges specified will be added to the AS Network.
// Parameters:
//  - line: single-line input containing space-separated sequences
//  - as_network: the AS Network to add the edge to
//  - rov_asns: a list of ASNs to enable ROV on
// Does not return anything. Throws a runtime error on failure.
// TODO make this add ROV to relevant ASes
static void parseRelationships(const std::string& line, ASNetwork& as_network, std::vector<uint32_t> rov_asns) {
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) {
        Edge e;
        // Try to parse; will throw an exception if it fails
        parseSequence(token, e);
        // Add ASNs to AS Network
		as_network.addAS(e.a);
		as_network.addAS(e.b);
        // Add relationship between ASNs to AS Network
		if (e.type == -1) {
			as_network.addProviderCustomer(e.a, e.b);
		} else if (e.type == 0) {
			as_network.addPeer(e.a, e.b);
		} else if (e.type == 1) {
			as_network.addProviderCustomer(e.b, e.a);
		} 
    }
}

// Print usage information to stdout.
// Parameters:
//  - prog: program name (typically argv[0]) used in usage text
static void printUsage(const char* prog) {
    std::cout << "Usage:\n"
              << "  " << prog << " --relationships <file> --announcements <file> [--rov-asns <file>] [--output <file>]\n\n"
              << "Options:\n"
              << "  --relationships <file>   Read relationships from file (required)\n"
              << "  --announcements <file>   CSV file with announcements (required)\n"
              << "  --rov-asns <file>        CSV file with ROV ASN list (optional)\n"
              << "  -o, --output <file>      Output CSV file for RIBs (optional, default: ribs.csv)\n\n"
              << "Relationships file format: each line is 'int|int|int|string' (example):\n"
              << "  1|11537|0|bgp\n"
              << "  2|3451|-1|bgp\n"
              << "  ...\n"
              << "Announcements CSV format:\n"
              << "  seed_asn,prefix,rov_invalid\n"
              << "  1,10.1.0.0/24,False\n"
              << "  2,10.2.0.0/16,True\n"
              << "  ...\n"
              << "ROV ASNs file format (list of ints):\n"
              << "  101\n"
              << "  202\n"
              << "  ...\n";
}

// Read the entire contents of a file into a string.
// Parameters:
//  - path: path to the file being read
//  - out: the string to copy the file's contents to
// Does not return anything. Throws a runtime error on failure.
static void readFileToString(const std::string& path, std::string& out) {
    std::ifstream ifs(path);
    if (!ifs) {
        throw std::runtime_error("failed to open file '" + path + "'");
    }
    std::ostringstream oss;
    std::string line;
    bool first = true;
    while (std::getline(ifs, line)) {
        // Remove surrounding whitespace and skip empty/comment lines
        std::string s = strip(line);
        if (s.empty()) continue;
        if (s.size() > 0 && s[0] == '#') continue;
        // Preserve whitespace separation between tokens/lines
        if (!first) oss << ' ';
        first = false;
        oss << s;
    }
    out = oss.str();
}

// Parse announcements CSV into a vector of Announcement objects.
// Expected CSV format: seed_asn,prefix,rov_invalid
// Parameters:
//  - csv_contents: string containing the CSV file's contents
//  - out: a vector to store the Announcements in
// Does not return anything. Throws a runtime error on failure.
static void readAnnouncementsCSV(const std::string &csv_contents, std::vector<Announcement> &out) {
    // Create a string stream to read the CSV line by line
    std::istringstream iss(csv_contents);
    std::string line;
    bool firstLine = true;
    while (std::getline(iss, line)) {
        // Strip whitespace & skip if empty
        line = strip(line);
        if (line.empty()) continue;
        
        // Skip header
        if (firstLine) {
            firstLine = false;
            continue;
        }
        
        // Split line into exactly three comma-separated fields
        auto parts = split(line, ',');
        if (parts.size() != 3) {
            throw std::runtime_error(
                "announcements CSV line must have exactly 3 fields (seed_asn,prefix,rov_invalid): '" + line + "'\n"
                + "Three shalt be the number thou shalt count, and the number of the counting shalt be three.\n"
                + "Four shalt thou not count, nor either count thou two, excepting that thou then proceed to three."
                + "Five is right out. =)"
            );
        }
        for (auto &p : parts) p = strip(p);
        
        // Parse seed_asn (first field) - the AS originating the announcement
        int seed_asn = 0;
        if (!parseToInt(parts[0], seed_asn)) {
            throw std::runtime_error("invalid ASN in announcements CSV: '" + parts[0] + "'");
        }
        
        // Extract prefix (second field) - the IP prefix being announced (e.g., "10.0.0.0/24")
        std::string prefix = parts[1];
        AddressFamily af = (prefix.find(':') != std::string::npos) ? AddressFamily::IPV6 : AddressFamily::IPV4;
        
        // Parse rov_invalid flag (third field) - indicates if announcement fails ROV validation
        std::string val = parts[2];
        bool rov_invalid = (val == "True");
        
        // Create and add announcement to output vector
        out.push_back(Announcement(
            prefix,
            af,
            static_cast<uint32_t>(seed_asn),
            ReceivedFrom::ORIGIN,
            rov_invalid
        ));
    }
    
    // Ensure at least one announcement was parsed
    if (out.empty()) {
        throw std::runtime_error("no announcements found in CSV contents");
    }
}

// Read ROV ASN list from CSV contents (one ASN per line).
// Parameters:
//  - csv_contents: string containing the CSV file's contents
//  - out: a vector to store the list of ROV-enabled ASNs to
// Does not return anything.
static void readROVASNsCSV(const std::string &csv_contents, std::vector<uint32_t> &out) {
    // Create a string stream to read the CSV line by line
    std::istringstream iss(csv_contents);
    std::string line;
    while (std::getline(iss, line)) {
        // Strip whitespace & skip if empty
        line = strip(line);
        if (line.empty()) continue;

        // Parse ASN from line
        int asn = 0;
        if (!parseToInt(line, asn)) continue;

        // Add to output vector
        out.push_back(static_cast<uint32_t>(asn));
    }
}

// Program entry point: handles CLI flags and file-based input.
// Recognized flags:
//  --relationships <file>      read relationships from file (required)
//  --announcements <file>      CSV file with announcements (required)
//  --rov-asns <file>           optional CSV file with ROV ASN list
//  -o, --output <file>         output CSV file for RIBs
int main(int argc, char **argv) {
    try {
        // --- Read command-line arguments ---
        std::string relationshipsPath;
        std::string announcementsPath;
        std::string rovASNsPath;
        std::string outputPath = "ribs.csv";
        // Handle help flag immediately and exit
        if ((argc == 1) || (argc == 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h"))) {
            printUsage(argv[0]);
            return 0;
        }
        // Parse flags & look for paths
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--relationships") {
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
                rovASNsPath = argv[++i];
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
        // Ensure required flags are present
        if (relationshipsPath.empty()) {
            std::cerr << "Error: --relationships <file> is required\n";
            printUsage(argv[0]);
            return 2;
        }
        if (announcementsPath.empty()) {
            std::cerr << "Error: --announcements <file> is required\n";
            printUsage(argv[0]);
            return 2;
        }

        // --- Read input files ---
        // Load relationships from file (saves to a string)
        std::string relationships;
        readFileToString(relationshipsPath, relationships);
        if (relationships.empty()) {
            throw std::runtime_error("relationships file is empty");
        }
        // Load announcements from file (and store in a vector)
        std::string announcements_str;
        std::vector<Announcement> announcements;
        readFileToString(announcementsPath, announcements_str);
        readAnnouncementsCSV(announcements_str, announcements);
        // Load ROV ASNs CSV file (if one is declared) (and store in a vector)
        std::vector<uint32_t> rov_asns;
        if (!rovASNsPath.empty()) {
            std::string rov_asns_str;
            readFileToString(rovASNsPath, rov_asns_str);
            readROVASNsCSV(rov_asns_str, rov_asns);
        }

        // --- AS Network construction ---
        // Validate relationships file text & build graph
        ASNetwork as_network;
        std::string err;
        parseRelationships(relationships, as_network, rov_asns);
		// Check for cycles
        std::cout << "AS Graph built successfully with " << as_network.nodes.size() << " nodes!\n";
        std::cout << "Ensuring AS Graph has no cycles...";
        if (as_network.graphHasProviderCustomerCycle()) {
            std::cout << std::endl;
            throw std::runtime_error("Cycle found in newly built AS Graph. Aborting!");
        } else {
            std::cout << "no cycles found!" << std::endl;;
        }

        // --- Propagate announcements ---
        for (auto &ann : announcements) {
            std::cout << "Seeding announcement: " << ann.toString() << std::endl;
            as_network.propagateAnnouncement(ann);
            std::cout << "Done seeding!" << std::endl;
        }

        // --- Dump output to CSV ---
        as_network.dumpInstalledRoutesCSV(outputPath);
        std::cout << "CSV written to '" << outputPath << "'" << std::endl;
        return 0;
    } catch (const std::exception &ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n";
        return 100;
    }
}
