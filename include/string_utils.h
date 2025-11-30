#pragma once

#include <string>
#include <vector>

// Strip whitespace from both ends of a string.
// Parameters:
//  - s: input string to strip
// Returns:
//  - a new string with leading and trailing whitespace removed
std::string strip(const std::string &s);

// Split a string into pieces using a single-character separator.
// Parameters:
//  - s: input string to split
//  - sep: separator character
// Returns:
//  - a vector of substrings; empty fields are preserved when separators are adjacent
std::vector<std::string> split(const std::string &s, char sep);

// Parse a string as an integer strictly (no trailing characters allowed).
// Parameters:
//  - s: input string to parse
//  - value: output parameter written when parsing succeeds
// Returns:
//  - true if the whole string represents an integer, false otherwise
bool parseToInt(const std::string &s, int &value);
