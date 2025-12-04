#pragma once
#include <string>

// Read the entire contents of a file into a string.
// Parameters:
//  - path: path to the file being read
//  - out: the string to copy the file's contents to
// Does not return anything. Throws a runtime error on failure.
void readFileToString(const std::string& path, std::string& out);