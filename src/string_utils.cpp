#include <cctype>
#include <limits>

#include "string_utils.h"

std::string strip(const std::string &s) {
    size_t start = 0;
    while (start < s.size() && std::isspace((unsigned char)s[start])) ++start;
    size_t end = s.size();
    while (end > start && std::isspace((unsigned char)s[end - 1])) --end;
    return s.substr(start, end - start);
}

std::vector<std::string> split(const std::string &s, char sep) {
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

bool parseToInt(const std::string &s, int &value) {
    if (s.empty()) return false;
    try {
        size_t idx = 0;
        long long tmp = std::stoll(s, &idx);
        if (idx != s.size()) return false;
        if (tmp < std::numeric_limits<int>::min() || tmp > std::numeric_limits<int>::max()) return false;
        value = static_cast<int>(tmp);
        return true;
    } catch (...) {
        return false;
    }
}