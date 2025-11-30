#include <algorithm>
#include <cctype>
#include <charconv>
#include <exception>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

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
              << "  " << prog << " -d|--download\n"
              << "  " << prog << " -i|--input <input-line>\n"
              << "  " << prog << " (no args for interactive mode)\n\n"
              << "Input format: one-line consisting of space-separated sequences,\n"
              << "each sequence must be 'int|int|int|string' (example):\n"
              << "  1|2|0|bgp 2|3|-1|bgp 3|4|0|bgp\n";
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

        // --- Parse command-line arguments ---
        // Recognize: -d|--download, -i|--input <line>
        if (argc >= 2) {
            std::string first = argv[1];
            if (first == "--download" || first == "-d") {
                // Download mode requested
                useDownload = true;
            } else if (first == "-i" || first == "--input") {
                // CLI input provided; join remaining argv parts into a single line
                if (argc < 3) {
                    std::cerr << "Error: missing argument for " << first << "\n";
                    printUsage(argv[0]);
                    return 2;
                }
                std::ostringstream oss;
                for (int i = 2; i < argc; ++i) {
                    if (i > 2) oss << ' ';
                    oss << argv[i];
                }
                inputLine = oss.str();
            } else {
                // Unknown option: show usage and exit with error
                std::cerr << "Unknown option: " << first << "\n";
                printUsage(argv[0]);
                return 2;
            }
        }

        // --- Handle download mode or interactive input ---
        if (useDownload) {
            // Use CAIDA downloader (stub). Per project rules, downloader output is considered pre-validated.
            inputLine = DownloadFromCAIDA();
            std::cout << "Downloaded input (length=" << inputLine.size() << ")\n";
        } else if (inputLine.empty()) {
            // Interactive mode: present a small menu to choose input method
            std::cout << "Interactive mode:\n";
            std::cout << "  1) Enter a manual input line\n";
            std::cout << "  2) Download latest CAIDA dataset\n";
            std::cout << "  3) Quit\n";
            std::cout << "Choose option [1-3]: ";

            std::string choice;
            if (!std::getline(std::cin, choice)) {
                std::cerr << "No input provided.\n";
                return 3;
            }
            choice = strip(choice);

            if (choice == "2") {
                // User selected download from CAIDA in interactive mode
                useDownload = true;
                inputLine = DownloadFromCAIDA();
                std::cout << "Downloaded input (length=" << inputLine.size() << ")\n";
            } else if (choice == "1") {
                std::cout << "Enter input line (example: 1|2|0|bgp 2|3|-1|mlp): ";
                if (!std::getline(std::cin, inputLine)) {
                    std::cerr << "No input provided.\n";
                    return 3;
                }
                inputLine = strip(inputLine);
            } else {
                std::cerr << "Aborted by user.\n";
                return 3;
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

        // --- Hardcoded announcement (for now) ---
        Announcement seed("1.2.0.0/16", AddressFamily::IPV4, 1, ReceivedFrom::ORIGIN);

        // Make sure origin exists and has a policy
        if (as_network.asn_to_index.find(1) != as_network.asn_to_index.end()) {
            uint32_t idx = as_network.asn_to_index[1];
            AS &origin = as_network.nodes[idx];
            if (!origin.policy) origin.policy = new BGP();
        }
        std::cout << "Seeding announcement: " << seed.toString() << std::endl;
        as_network.propagateAnnouncement(seed);

        // Print which ASes installed the prefix
        std::cout << "\nLocal RIB installations for prefix 1.2.0.0/16:\n";
        for (const AS &n : as_network.nodes) {
            if (!n.policy) continue;
            BGP *bp = dynamic_cast<BGP*>(n.policy);
            if (!bp) continue;
            if (bp->hasLocal("1.2.0.0/16")) {
                Announcement a = bp->getLocal("1.2.0.0/16");
                std::cout << "AS " << n.ASN << ": " << a.toString() << std::endl;
            }
        }

        return 0;
    } catch (const std::exception &ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n";
        return 100;
    }
}
