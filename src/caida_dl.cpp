#include "caida_dl.h"
#include <curl/curl.h>
#include <vector>
#include <algorithm>
#include <iostream>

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
