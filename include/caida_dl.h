#pragma once
#include <string>

// BASE_CAIDA_URL
// A global constant representing the CAIDA serial-2 dataset directory.
extern const std::string BASE_CAIDA_URL;

// get_latest_caida_serial2_url()
// Fetches the directory listing from BASE_CAIDA_URL and returns the full URL
// of the most recent .as-rel2.txt.bz2 file.
//
// Returns:
//   - std::string containing the URL of the latest dataset entry
//   - empty string on failure
std::string get_latest_caida_serial2_url();

// download_caida_dataset()
// Fetches a CAIDA dataset from target_url, unzipping it and returning
// its sanitized contents as a C++ string.
// Parameters:
//  - target_url: URL to fetch from
// Returns:
//  - a string containing its space-separated contents, such as:
//    "1|2|-1|bgp 2|4|0|mlp,bgp"
std::string download_caida_dataset(std::string target_url);