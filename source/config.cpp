#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

static const char* kActiveUserFile = "sdmc:/switch/gba-nso/active_user.txt";
static const char* kLegacyConfigPath = "sdmc:/switch/gba-nso/config.ini";
static const char* kRaTxtPath = "sdmc:/switch/gba-nso/retroachievements.txt";

static std::string trimStr(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    return s;
}

static std::string toLowerStr(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static void mkdirRecursive(const std::string& path) {
    std::string current;
    for (size_t i = 0; i < path.size(); ++i) {
        current += path[i];
        if (path[i] == '/' && current.size() > 1 && current != "sdmc:/") {
            mkdir(current.c_str(), 0777);
        }
    }
    mkdir(path.c_str(), 0777);
}

std::string loadSavedActiveUserId() {
    std::ifstream in(kActiveUserFile);
    if (!in.is_open()) return "";
    std::string uid;
    std::getline(in, uid);
    return trimStr(uid);
}

void saveActiveUserId(const std::string& userId) {
    mkdirRecursive("sdmc:/switch/gba-nso");
    std::ofstream out(kActiveUserFile);
    if (out.is_open()) {
        out << userId << "\n";
    }
}

void setConfigUser(AppConfig& cfg, const std::string& userId) {
    std::string uid = userId.empty() ? "default" : userId;
    cfg.activeUserId = uid;
    std::string base = "sdmc:/switch/gba-nso/users/" + uid;
    cfg.savesDir = base + "/saves";
    cfg.statesDir = base + "/states";
    cfg.trophiesPath = base + "/offline_trophies.ini";
    cfg.userConfigPath = base + "/config.ini";
}

void ensureAppDirectories(const AppConfig& cfg) {
    mkdirRecursive("sdmc:/switch/gba-nso");
    mkdirRecursive(cfg.romsDir);
    mkdirRecursive(cfg.coversDir);
    mkdirRecursive("sdmc:/switch/gba-nso/users/" + cfg.activeUserId);
    mkdirRecursive(cfg.savesDir);
    mkdirRecursive(cfg.statesDir);
}

bool AppConfig::isFavorite(const std::string& filename) const {
    return std::find(favorites.begin(), favorites.end(), filename) != favorites.end();
}

void AppConfig::toggleFavorite(const std::string& filename) {
    auto it = std::find(favorites.begin(), favorites.end(), filename);
    if (it != favorites.end()) {
        favorites.erase(it);
    } else {
        favorites.push_back(filename);
    }
}

bool loadConfig(AppConfig& cfg) {
    std::string uid = cfg.activeUserId;
    setConfigUser(cfg, uid);

    // Reset per-user fields before loading
    cfg.favorites.clear();
    cfg.raUsername.clear();
    cfg.raApiKey.clear();
    cfg.raToken.clear();
    cfg.raPassword.clear();
    cfg.favoritesOnly = false;

    std::ifstream in(cfg.userConfigPath);
    if (!in.is_open()) {
        // Fallback to legacy config.ini on first run for primary user
        in.open(kLegacyConfigPath);
    }

    if (in.is_open()) {
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(0, eq);
            std::string val = trimStr(line.substr(eq + 1));

            if (key == "roms_dir" && !val.empty()) cfg.romsDir = val;
            else if (key == "covers_dir" && !val.empty()) cfg.coversDir = val;
            else if (key == "api_key" && !val.empty()) cfg.apiKey = val;
            else if (key == "ra_username") cfg.raUsername = val;
            else if (key == "ra_api_key") cfg.raApiKey = val;
            else if (key == "ra_token") cfg.raToken = val;
            else if (key == "filter") cfg.filter = static_cast<ScreenFilter>(std::stoi(val) % 4);
            else if (key == "bezel_mode") cfg.bezelMode = std::stoi(val) % 7;
            else if (key == "show_bezel") cfg.bezelMode = (val == "1" || val == "true") ? 0 : 6;
            else if (key == "favorites_only") cfg.favoritesOnly = (val == "1" || val == "true");
            else if (key == "auto_fetch_covers") cfg.autoFetchCovers = (val == "1" || val == "true");
            else if (key == "trophy_popups") cfg.trophyPopups = (val == "1" || val == "true");
            else if (key == "favorite" && !val.empty()) cfg.favorites.push_back(val);
        }
    }

    // Also read user-friendly Notepad file sdmc:/switch/gba-nso/retroachievements.txt if present
    std::ifstream raIn(kRaTxtPath);
    if (raIn.is_open()) {
        std::string rline;
        while (std::getline(raIn, rline)) {
            rline = trimStr(rline);
            if (rline.empty() || rline[0] == '#' || rline[0] == ';') continue;
            size_t eq = rline.find('=');
            if (eq == std::string::npos) eq = rline.find(':');
            if (eq == std::string::npos) continue;

            std::string k = toLowerStr(trimStr(rline.substr(0, eq)));
            std::string v = trimStr(rline.substr(eq + 1));
            if (v.empty()) continue;

            if (k == "usuario" || k == "user" || k == "username") {
                if (cfg.raUsername != v) {
                    cfg.raUsername = v;
                    cfg.raToken.clear();
                }
            } else if (k == "api" || k == "apikey" || k == "api_key" || k == "web_api_key") {
                cfg.raApiKey = v;
            } else if (k == "senha" || k == "password" || k == "pass") {
                cfg.raPassword = v;
            } else if (k == "token") {
                cfg.raToken = v;
            }
        }
    }
    return true;
}

bool saveConfig(const AppConfig& cfg) {
    mkdirRecursive("sdmc:/switch/gba-nso/users/" + cfg.activeUserId);
    std::ofstream out(cfg.userConfigPath);
    if (!out.is_open()) return false;

    out << "roms_dir=" << cfg.romsDir << "\n";
    out << "covers_dir=" << cfg.coversDir << "\n";
    out << "api_key=" << cfg.apiKey << "\n";
    out << "ra_username=" << cfg.raUsername << "\n";
    out << "ra_api_key=" << cfg.raApiKey << "\n";
    out << "ra_token=" << cfg.raToken << "\n";
    out << "filter=" << static_cast<int>(cfg.filter) << "\n";
    out << "bezel_mode=" << cfg.bezelMode << "\n";
    out << "favorites_only=" << (cfg.favoritesOnly ? 1 : 0) << "\n";
    out << "auto_fetch_covers=" << (cfg.autoFetchCovers ? 1 : 0) << "\n";
    out << "trophy_popups=" << (cfg.trophyPopups ? 1 : 0) << "\n";
    for (const auto& fav : cfg.favorites) {
        out << "favorite=" << fav << "\n";
    }
    return true;
}
