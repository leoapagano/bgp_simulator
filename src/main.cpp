#include <algorithm>
#include <cctype>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

// NOTE: This is a placeholder class for what will eventually become the AS graph nodes
struct Entry {
    int a;
    int b;
    int c;
    std::string proto;
};

// Strip whitespace from both ends of a string.
// Parameters:
//  - s: input string to strip
// Returns:
//  - a new string with leading and trailing whitespace removed
static inline std::string strip(const std::string &s) {
    size_t start = 0;
    while (start < s.size() && std::isspace((unsigned char)s[start])) ++start;
    size_t end = s.size();
    while (end > start && std::isspace((unsigned char)s[end - 1])) --end;
    return s.substr(start, end - start);
}

// Split a string into pieces using a single-character separator.
// Parameters:
//  - s: input string to split
//  - sep: separator character
// Returns:
//  - a vector of substrings; empty fields are preserved when separators are adjacent
static std::vector<std::string> split(const std::string &s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : s) {
        if (ch == sep) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(ch);
        }
    }
    out.push_back(cur);
    return out;
}

// Parse a string as an integer strictly (no trailing characters allowed).
// Parameters:
//  - s: input string to parse
//  - value: output parameter written when parsing succeeds
// Returns:
//  - true if the whole string represents an integer, false otherwise
static bool parseIntStrict(const std::string &s, int &value) {
    try {
        size_t idx = 0;
        long v = std::stol(s, &idx);
        if (idx != s.size()) return false;
        value = static_cast<int>(v);
        return true;
    } catch (...) {
        return false;
    }
}

// Parse a single sequence of the form "int|int|int|string" into an Entry.
// Parameters:
//  - seq: input token expected to be four pipe-separated fields
//  - out: output Entry to populate on success
//  - err: output error message set on failure
// Returns:
//  - true on success, false on failure (and sets `err`)
static bool parseSequence(const std::string &seq, Entry &out, std::string &err) {
    auto parts = split(seq, '|');
    if (parts.size() != 4) {
        err = "expected 4 fields separated by '|' in sequence '" + seq + "'";
        return false;
    }
    for (auto &p : parts) p = strip(p);
    int a, b, c;
    if (!parseIntStrict(parts[0], a)) {
        err = "first field is not a valid integer in sequence '" + seq + "'";
        return false;
    }
    if (!parseIntStrict(parts[1], b)) {
        err = "second field is not a valid integer in sequence '" + seq + "'";
        return false;
    }
    if (!parseIntStrict(parts[2], c)) {
        err = "third field is not a valid integer in sequence '" + seq + "'";
        return false;
    }
    // The third field represents relationship type and must be one of: -1, 0, 1
    if (!(c == -1 || c == 0 || c == 1)) {
        err = "third field must be one of -1, 0, or 1 in sequence '" + seq + "'";
        return false;
    }
    if (parts[3].empty()) {
        err = "fourth field (string) is empty in sequence '" + seq + "'";
        return false;
    }
    out.a = a; out.b = b; out.c = c; out.proto = parts[3];
    return true;
}

// Validate and parse an entire input line consisting of space-separated sequences.
// Parameters:
//  - line: single-line input containing space-separated sequences
//  - out: vector populated with parsed Entry objects on success
//  - err: output error message set on failure
// Returns:
//  - true if at least one valid sequence was parsed and all tokens are valid
static bool parseInputLine(const std::string &line, std::vector<Entry> &out, std::string &err) {
    out.clear();
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) {
        Entry e;
        if (!parseSequence(token, e, err)) {
            return false;
        }
        out.push_back(e);
    }
    if (out.empty()) {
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
	// TODO - NOT IMPLEMENTED
	// Dummy payload below
    return "0|1|0|bgp 3|4|-1|mlp,bgp";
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
            // Interactive mode: prompt and read exactly one line from stdin
            std::cout << "Interactive mode: input should take the form\n";
            std::cout << "\t1|2|-1|bgp 2|3|0|mlp 3|4|0|bgp,mlp\n";
            std::cout << "Enter input line: ";
            if (!std::getline(std::cin, inputLine)) {
                std::cerr << "No input provided.\n";
                return 3;
            }
            inputLine = strip(inputLine);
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
        std::vector<Entry> entries;
        std::string err;
        if (!parseInputLine(inputLine, entries, err)) {
            if (useDownload) {
                std::cerr << "Warning: downloaded input failed validation: " << err << "\n";
                // leave `entries` empty and continue so we can print fallback output
            } else {
                std::cerr << "Input validation error: " << err << "\n";
                return 5;
            }
        }

        // --- Post-parse behavior: print parsed entries or fallback payload ---
        if (!entries.empty()) {
            std::cout << "Parsed " << entries.size() << " entries:\n";
            for (size_t i = 0; i < entries.size(); ++i) {
                const auto &e = entries[i];
                std::cout << "  [" << i << "] " << e.a << " | " << e.b << " | " << e.c << " | " << e.proto << "\n";
            }
        } else if (useDownload) {
            // Downloaded input couldn't be parsed; print raw payload as fallback
            std::cout << "Downloaded (raw) payload: " << inputLine << "\n";
        }

        return 0;
    } catch (const std::exception &ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n";
        return 100;
    }
}
