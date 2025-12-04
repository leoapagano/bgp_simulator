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