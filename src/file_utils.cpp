#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "string_utils.h"

void readFileToString(const std::string& path, std::string& out) {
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

void writeStringToFile(const std::string& path, const std::string& in) {
    // Open file for writing (truncate if exists, create if doesn't)
    std::ofstream ofs(path);
    if (!ofs) throw std::runtime_error("failed to open file for writing '" + path + "'");

    // Write the entire string to the file
    ofs << in;
    
    // Check for write errors
    if (!ofs) throw std::runtime_error("failed to write to file '" + path + "'");
}