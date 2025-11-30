#include "caida_dl.h"
#include <curl/curl.h>
#include <vector>
#include <algorithm>
#include <iostream>
#include <string>
#include <sstream>
#include <bzlib.h>

const std::string BASE_CAIDA_URL = "https://publicdata.caida.org/datasets/as-relationships/serial-2/";

static size_t write_cb(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t total = size * nmemb;
    std::string *s = (std::string*)userp;
    s->append((char*)contents, total);
    return total;
}

std::string get_latest_caida_serial2_url() {
    CURL *curl = curl_easy_init();
    if (!curl) return "";

    std::string html;
    curl_easy_setopt(curl, CURLOPT_URL, BASE_CAIDA_URL.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &html);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        std::cerr << "curl error: " << curl_easy_strerror(res) << std::endl;
        return "";
    }

    std::vector<std::string> files;
    size_t pos = 0;
    while (true) {
        size_t p = html.find("href=\"", pos);
        if (p == std::string::npos) break;
        p += 6;
        size_t q = html.find('"', p);
        if (q == std::string::npos) break;

        std::string fname = html.substr(p, q - p);
        if (fname.find(".as-rel2.txt.bz2") != std::string::npos) {
            files.push_back(fname);
        }
        pos = q + 1;
    }

    if (files.empty()) return "";

    std::sort(files.begin(), files.end());
    return BASE_CAIDA_URL + files.back();
}

std::string download_caida_dataset(std::string target_url) {
    // Return empty string for empty URLs
    if (target_url.empty()) return "";

    // Fetch .as-rel2.txt.bz2 file
    CURL *curl = curl_easy_init();
    if (!curl) return "";

    std::string compressed;
    curl_easy_setopt(curl, CURLOPT_URL, target_url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &compressed);
    // Use a reasonable timeout
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        std::cerr << "curl error: " << curl_easy_strerror(res) << std::endl;
        return "";
    }

    if (compressed.empty()) return "";

    // Decompress bz2 payload in memory. Start with a destination buffer
    // estimate and grow if it's not large enough.
    unsigned int srcLen = static_cast<unsigned int>(compressed.size());
    unsigned int destLen = srcLen * 6 + 1024; // heuristic starting size
    const unsigned int MAX_DEST = 500u * 1024u * 1024u; // 500 MB cap
    std::string decompressed;
    int bzret = BZ_OK;

    while (true) {
        if (destLen > MAX_DEST) {
            std::cerr << "decompression target too large" << std::endl;
            return "";
        }
        decompressed.assign(destLen, '\0');
        bzret = BZ2_bzBuffToBuffDecompress(&decompressed[0], &destLen,
                                          const_cast<char*>(compressed.data()), srcLen,
                                          0, 0);
        if (bzret == BZ_OK) break;
        if (bzret == BZ_OUTBUFF_FULL) {
            // increase buffer and retry
            destLen *= 2;
            continue;
        }
        // other errors
        std::cerr << "bz2 decompress error: " << bzret << std::endl;
        return "";
    }

    decompressed.resize(destLen);

    // Now sanitize: remove lines that start with '#' (after trimming leading whitespace)
    // and join remaining lines with spaces.
    std::istringstream iss(decompressed);
    std::string line;
    std::string out;
    bool first = true;
    while (std::getline(iss, line)) {
        // trim leading whitespace
        size_t i = 0;
        while (i < line.size() && std::isspace((unsigned char)line[i])) ++i;
        if (i == line.size()) continue; // empty line
        if (line[i] == '#') continue; // comment
        // trim trailing whitespace
        size_t j = line.size();
        while (j > i && std::isspace((unsigned char)line[j-1])) --j;
        std::string piece = line.substr(i, j - i);
        if (piece.empty()) continue;
        if (!first) out.push_back(' ');
        out += piece;
        first = false;
    }

    return out;
}
