#include "cover_fetcher.hpp"

#include <cctype>
#include <cstdio>
#include <curl/curl.h>
#include <iomanip>
#include <sstream>

static size_t writeFileCallback(void* ptr, size_t size, size_t nmemb, void* stream) {
    FILE* f = static_cast<FILE*>(stream);
    return std::fwrite(ptr, size, nmemb, f);
}

static size_t writeStringCallback(void* ptr, size_t size, size_t nmemb, void* userdata) {
    std::string* out = static_cast<std::string*>(userdata);
    out->append(static_cast<const char*>(ptr), size * nmemb);
    return size * nmemb;
}

static std::string urlEncode(const std::string& value) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;

    for (unsigned char c : value) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << c;
        } else {
            escaped << std::uppercase;
            escaped << '%' << std::setw(2) << int(c);
            escaped << std::nouppercase;
        }
    }
    return escaped.str();
}

static std::string normalizeRomTitle(const std::string& raw) {
    std::string s = raw;
    for (char& c : s) {
        if (c == '_') c = ' ';
    }
    // Strip leading "0123 - " numbering if present
    size_t i = 0;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
    if (i > 0 && i + 3 <= s.size() && s.substr(i, 3) == " - ") {
        s = s.substr(i + 3);
    }
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

static bool downloadUrlToFile(CURL* curl, const std::string& url, const std::string& outPath) {
    FILE* f = std::fopen(outPath.c_str(), "wb");
    if (!f) return false;

    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeFileCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, f);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "GBA-NSO-Switch/1.0");

    CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    std::fclose(f);

    if (res != CURLE_OK || httpCode != 200) {
        std::remove(outPath.c_str());
        return false;
    }
    return true;
}

static bool fetchJson(CURL* curl, const std::string& url, const std::string& bearerToken, std::string& outJson) {
    outJson.clear();
    curl_easy_reset(curl);

    struct curl_slist* headers = nullptr;
    if (!bearerToken.empty()) {
        std::string auth = "Authorization: Bearer " + bearerToken;
        headers = curl_slist_append(headers, auth.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeStringCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &outJson);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "GBA-NSO-Switch/1.0");

    CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    if (headers) curl_slist_free_all(headers);

    return (res == CURLE_OK && httpCode == 200 && !outJson.empty());
}

static std::string extractFirstJsonInt(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\":";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos += needle.size();
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '"')) ++pos;
    std::string num;
    while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos]))) {
        num += json[pos++];
    }
    return num;
}

static std::string extractFirstJsonUrl(const std::string& json) {
    std::string needle = "\"url\":\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos += needle.size();
    std::string url;
    while (pos < json.size() && json[pos] != '"') {
        if (json[pos] == '\\' && pos + 1 < json.size() && json[pos + 1] == '/') {
            url += '/';
            pos += 2;
        } else {
            url += json[pos++];
        }
    }
    return url;
}

static bool trySteamGridDb(CURL* curl, const std::string& title, const std::string& apiKey, const std::string& outPath) {
    if (apiKey.empty() || title.empty()) return false;

    std::string searchUrl = "https://www.steamgriddb.com/api/v2/search/autocomplete/" + urlEncode(title);
    std::string searchJson;
    if (!fetchJson(curl, searchUrl, apiKey, searchJson)) return false;

    std::string gameId = extractFirstJsonInt(searchJson, "id");
    if (gameId.empty()) return false;

    std::string gridsUrl = "https://www.steamgriddb.com/api/v2/grids/game/" + gameId + "?dimensions=600x900,512x512,1024x1024";
    std::string gridsJson;
    if (!fetchJson(curl, gridsUrl, apiKey, gridsJson)) {
        gridsUrl = "https://www.steamgriddb.com/api/v2/grids/game/" + gameId;
        if (!fetchJson(curl, gridsUrl, apiKey, gridsJson)) return false;
    }

    std::string imgUrl = extractFirstJsonUrl(gridsJson);
    if (imgUrl.empty()) return false;

    return downloadUrlToFile(curl, imgUrl, outPath);
}

int fetchMissingCovers(
    std::vector<GbaGame>& games,
    const std::string& coversDir,
    const std::string& apiKey,
    const std::function<void(int current, int total, const std::string& title)>& progressCb
) {
    CURL* curl = curl_easy_init();
    if (!curl) return 0;

    int downloaded = 0;
    int total = static_cast<int>(games.size());
    const std::string base = "https://thumbnails.libretro.com/Nintendo%20-%20Game%20Boy%20Advance/Named_Boxarts/";

    for (int i = 0; i < total; ++i) {
        auto& g = games[i];
        if (g.hasCover) continue;
        if (progressCb) progressCb(i + 1, total, g.displayName);

        std::string cleanNorm = normalizeRomTitle(g.displayName);
        std::string stemNorm = normalizeRomTitle(g.stem);

        std::vector<std::string> namesToTry = {
            g.stem,
            stemNorm,
            cleanNorm + " (USA)",
            cleanNorm + " (USA, Europe)",
            cleanNorm + " (Europe)",
            cleanNorm + " (Japan)",
            cleanNorm
        };

        std::string outPath = coversDir + "/" + g.stem + ".png";
        bool ok = false;
        for (const auto& name : namesToTry) {
            if (name.empty()) continue;
            std::string url = base + urlEncode(name) + ".png";
            if (downloadUrlToFile(curl, url, outPath)) {
                ok = true;
                break;
            }
        }

        if (!ok && !apiKey.empty()) {
            ok = trySteamGridDb(curl, cleanNorm, apiKey, outPath);
        }

        if (ok) {
            g.coverPath = outPath;
            g.hasCover = true;
            ++downloaded;
        }
    }

    curl_easy_cleanup(curl);
    return downloaded;
}

std::vector<SgdbCandidate> searchSteamGridDbCovers(const std::string& query, const std::string& apiKey) {
    std::vector<SgdbCandidate> results;
    if (query.empty() || apiKey.empty()) return results;

    CURL* curl = curl_easy_init();
    if (!curl) return results;

    std::string searchUrl = "https://www.steamgriddb.com/api/v2/search/autocomplete/" + urlEncode(query);
    std::string searchJson;
    if (fetchJson(curl, searchUrl, apiKey, searchJson)) {
        size_t pos = 0;
        while (results.size() < 5) {
            size_t idPos = searchJson.find("\"id\":", pos);
            if (idPos == std::string::npos) break;
            size_t nextId = searchJson.find("\"id\":", idPos + 5);
            std::string slice = (nextId == std::string::npos)
                ? searchJson.substr(idPos)
                : searchJson.substr(idPos, nextId - idPos);

            // Extract id
            size_t numStart = slice.find("\"id\":") + 5;
            while (numStart < slice.size() && slice[numStart] == ' ') ++numStart;
            std::string gid;
            while (numStart < slice.size() && std::isdigit(static_cast<unsigned char>(slice[numStart]))) {
                gid += slice[numStart++];
            }

            // Extract name
            std::string gname;
            size_t npos = slice.find("\"name\":\"");
            if (npos != std::string::npos) {
                npos += 8;
                while (npos < slice.size() && slice[npos] != '"') {
                    gname += slice[npos++];
                }
            }

            if (!gid.empty() && !gname.empty()) {
                std::string gridsUrl = "https://www.steamgriddb.com/api/v2/grids/game/" + gid;
                std::string gridsJson;
                if (fetchJson(curl, gridsUrl, apiKey, gridsJson)) {
                    std::string imgUrl = extractFirstJsonUrl(gridsJson);
                    if (!imgUrl.empty()) {
                        results.push_back({gname, imgUrl});
                    }
                }
            }
            pos = (nextId == std::string::npos) ? searchJson.size() : nextId;
        }
    }

    curl_easy_cleanup(curl);
    return results;
}

bool downloadCoverFromUrl(const std::string& url, const std::string& outPath) {
    if (url.empty() || outPath.empty()) return false;
    CURL* curl = curl_easy_init();
    if (!curl) return false;
    bool ok = downloadUrlToFile(curl, url, outPath);
    curl_easy_cleanup(curl);
    return ok;
}
