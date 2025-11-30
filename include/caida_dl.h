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
