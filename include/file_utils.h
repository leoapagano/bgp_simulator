#pragma once

#include <string>

// Read the entire contents of a file into a string.
// Parameters:
//  - path: path to the file being read
//  - out: the string to copy the file's contents to
// Does not return anything. Throws a runtime error on failure.
void readFileToString(const std::string& path, std::string& out);

// Write a string to a file, overwriting any existing contents.
// Parameters:
//  - path: path to the file to write
//  - in: the string to write to the file
// Does not return anything. Throws a runtime error on failure.
void writeStringToFile(const std::string& path, const std::string& in);