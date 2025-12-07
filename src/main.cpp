#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <exception>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>
#include <fstream>

#include "as_network.h"
#include "file_utils.h"
#include "string_utils.h"
#include "announcement.h"

// Global debug flag accessible throughout the codebase
bool DEBUG = false;

// ProgramInputs is a temporary, single-use object.
// I think you can guess what it stores.
struct ProgramInputs {
    std::string relationshipsPath;
    std::string announcementsPath;
    std::string rovASNsPath;
    std::string outputPath = "ribs.csv";
    bool verbose = false;
};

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
static void parseRelationships(const std::string& line, ASNetwork& as_network, std::vector<uint32_t> rov_asns) {
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) {
        Edge e;
        // Try to parse; will throw an exception if it fails
        parseSequence(token, e);
        // Add ASNs to AS Network
		as_network.addAS(
            e.a,
            std::find(rov_asns.begin(), rov_asns.end(), e.a) != rov_asns.end()
        );
		as_network.addAS(
            e.b,
            std::find(rov_asns.begin(), rov_asns.end(), e.b) != rov_asns.end()
        );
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
              << "  " << prog << " --relationships <file> --announcements <file> [--rov-asns <file>] [--output <file>] [-v|--verbose]\n\n"
              << "Options:\n"
              << "  --relationships <file>   Read relationships from file (required)\n"
              << "  --announcements <file>   CSV file with announcements (required)\n"
              << "  --rov-asns <file>        CSV file with ROV ASN list (optional)\n"
              << "  -o, --output <file>      Output CSV file for RIBs (optional, default: ribs.csv)\n"
              << "  -v, --verbose            Enable debug logging (optional)\n\n"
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

// Parse announcements CSV into a vector of Announcement objects.
// Expected CSV format: seed_asn,prefix,rov_invalid
// Parameters:
//  - csv_contents: string containing the CSV file's contents
//  - out: a vector to store the Announcements in
// Does not return anything. Throws a runtime error on failure.
static void readAnnouncementsCSV(const std::string &csv_contents, std::vector<Announcement> &out) {
    // Split by spaces to get individual rows
    std::istringstream iss(csv_contents);
    std::string row;
    bool firstRow = true;
    while (iss >> row) {
        // Strip whitespace & skip if empty
        row = strip(row);
        if (row.empty()) continue;
        
        // Skip header
        if (firstRow) {
            firstRow = false;
            continue;
        }
        
        // Split row into exactly three comma-separated fields
        auto parts = split(row, ',');
        if (parts.size() != 3) {
            throw std::runtime_error(
                "announcements CSV row must have exactly 3 fields (seed_asn,prefix,rov_invalid): '" + row + "'\n"
                + "Three shalt be the number thou shalt count, and the number of the counting shalt be three.\n"
                + "Four shalt thou not count, nor either count thou two, excepting that thou then proceed to three.\n"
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
        
        // Parse rov_invalid flag (third field) - indicates if announcement fails ROV validation
        std::string val = parts[2];
        bool rov_invalid = (val == "True");
        
        // Create and add announcement to output vector
        out.push_back(Announcement(
            prefix,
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
    // Split by spaces to get individual ASNs
    std::istringstream iss(csv_contents);
    std::string asn_str;
    while (iss >> asn_str) {
        // Strip whitespace & skip if empty
        asn_str = strip(asn_str);
        if (asn_str.empty()) continue;

        // Parse ASN from string
        int asn = 0;
        if (!parseToInt(asn_str, asn)) continue;

        // Add to output vector
        out.push_back(static_cast<uint32_t>(asn));
    }
}

// Parse program flags and save them to a ProgramInputs object.
// May throw a runtime error on failure.
// Recognized flags:
//  --relationships <file>      read relationships from file (required)
//  --announcements <file>      CSV file with announcements (required)
//  --rov-asns <file>           optional CSV file with ROV ASN list
//  -o, --output <file>         output CSV file for RIBs
static ProgramInputs parseProgramFlags(int argc, char** argv) {
    ProgramInputs input;
    // Handle help flag immediately and exit
    if ((argc == 1) || (argc == 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h"))) {
        printUsage(argv[0]);
        throw std::runtime_error("");
    }
    // Parse flags & look for paths
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--relationships") {
            if (i + 1 >= argc) {
                printUsage(argv[0]);
                throw std::runtime_error("missing argument for --relationships");
            }
            input.relationshipsPath = argv[++i];
        } else if (a == "--announcements") {
            if (i + 1 >= argc) {
                printUsage(argv[0]);
                throw std::runtime_error("missing argument for --announcements");
            }
            input.announcementsPath = argv[++i];
        } else if (a == "--rov-asns") {
            if (i + 1 >= argc) {
                printUsage(argv[0]);
                throw std::runtime_error("missing argument for --rov-asns");
            }
            input.rovASNsPath = argv[++i];
        } else if (a == "-o" || a == "--output") {
            if (i + 1 >= argc) {
                printUsage(argv[0]);
                throw std::runtime_error("missing argument for --output");
            }
            input.outputPath = argv[++i];
        } else if (a == "-v" || a == "--verbose") {
            input.verbose = true;
        } else if (a == "--help" || a == "-h") {
            printUsage(argv[0]);
            throw std::runtime_error("");
        } else {
            printUsage(argv[0]);
            throw std::runtime_error("unknown option: " + a);
        }
    }
    // Ensure required flags are present
    if (input.relationshipsPath.empty()) {
        printUsage(argv[0]);
        throw std::runtime_error("--relationships <file> is required");
    }
    if (input.announcementsPath.empty()) {
        printUsage(argv[0]);
        throw std::runtime_error("--announcements <file> is required");
    }
    return input;
}

// Main program control flow
int main(int argc, char **argv) {
    try {
        // --- Read input files ---
        // Parse user CLI inputs
        ProgramInputs input = parseProgramFlags(argc, argv);
        // Set global DEBUG flag based on verbose input
        DEBUG = input.verbose;
        // Load relationships from file (saves to a string)
        std::string relationships;
        readFileToString(input.relationshipsPath, relationships);
        if (relationships.empty()) {
            throw std::runtime_error("relationships file is empty");
        }
        // Load announcements from file (and store in a vector)
        std::string announcements_str;
        std::vector<Announcement> announcements;
        readFileToString(input.announcementsPath, announcements_str);
        readAnnouncementsCSV(announcements_str, announcements);
        // Load ROV ASNs CSV file (if one is declared) (and store in a vector)
        std::vector<uint32_t> rov_asns;
        if (!input.rovASNsPath.empty()) {
            std::string rov_asns_str;
            readFileToString(input.rovASNsPath, rov_asns_str);
            readROVASNsCSV(rov_asns_str, rov_asns);
            std::cout << rov_asns.size() << " nodes have ROV enabled." << std::endl;
        }

        // --- AS Network construction ---
        // Validate relationships file text & build graph
        std::cout << "Building AS Network..." << std::endl;
        ASNetwork as_network;
        std::string err;
        parseRelationships(relationships, as_network, rov_asns);
		// Check for cycles
        if (as_network.graphHasProviderCustomerCycle()) {
            throw std::runtime_error("cycle found in newly built AS Network");
        }
        std::cout << "No cycles found. AS Network built successfully with " << as_network.nodes.size() << " nodes!" << std::endl;
        // Print AS Network in debug mode
        if (DEBUG) {
            std::cout << as_network.to_string() << std::endl;
        }
        // Flatten graph
        std::cout << "Flattening AS Network..." << std::endl;
        // Print flattened graph in debug mode
        std::vector<std::vector<uint32_t>> flattened = as_network.flatten();
        if (DEBUG) {
            std::cout << "Flattened graph:" << std::endl;
            int count = 0;
            for (auto& subvector : flattened) {
                std::cout << "\tRank " << count << ": [";
                for (uint32_t i : subvector) {
                    std::cout << i << ", ";
                }
                std::cout << "]" << std::endl;
                count++;
            }
        }
        std::cout << "Done! Ready to seed announcements." << std::endl;

        // --- Seed and propagate announcements ---
        int n = 1;
        uint32_t target_asn;
        for (auto &ann : announcements) {
            std::cout << "Seeding announcement " << n << " of " << announcements.size() << ": " << ann.toString() << std::endl;
            target_asn = ann.next_hop;
            as_network.nodes[target_asn].store_announcement(ann);
            n++;
        }
        std::cout << "Done seeding! Propagating..." << std::endl;
        as_network.propagate(flattened);
        std::cout << "Done propagating!" << std::endl;

        // --- Dump output to CSV ---
        std::string csv_output = as_network.to_csv();
        writeStringToFile(input.outputPath, csv_output);
        std::cout << "CSV written to '" << input.outputPath << "'" << std::endl;
        return 0;
    } catch (const std::exception &ex) {
        if (std::strcmp(ex.what(), "")) std::cerr << "Error: " << ex.what() << "\n";
        return 100;
    }
}
