#pragma once

#include <string>
#include <vector>

enum class ScreenFilter {
    Crt = 0,
    Original = 1,
    PixelPerfect = 2,
    LcdGrid = 3
};

struct AppConfig {
    std::string activeUserId = "default";
    std::string romsDir = "sdmc:/switch/gba-nso/roms";
    std::string coversDir = "sdmc:/switch/gba-nso/covers";
    std::string savesDir = "sdmc:/switch/gba-nso/users/default/saves";
    std::string statesDir = "sdmc:/switch/gba-nso/users/default/states";
    std::string trophiesPath = "sdmc:/switch/gba-nso/users/default/offline_trophies.ini";
    std::string userConfigPath = "sdmc:/switch/gba-nso/users/default/config.ini";
    std::string apiKey = "dfe07460786bc32c8d58f8a932b014e0";
    std::string raUsername;
    std::string raApiKey;
    std::string raToken;
    std::string raPassword; // transient from retroachievements.txt
    ScreenFilter filter = ScreenFilter::Crt;
    int bezelMode = 0; // 0: NSO, 1: Blue, 2: Purple, 3: Green, 4: Red, 5: Yellow, 6: None
    bool favoritesOnly = false;
    bool autoFetchCovers = true;
    bool trophyPopups = true;
    std::vector<std::string> favorites;

    bool isFavorite(const std::string& filename) const;
    void toggleFavorite(const std::string& filename);
};

void setConfigUser(AppConfig& cfg, const std::string& userId);
bool loadConfig(AppConfig& cfg);
bool saveConfig(const AppConfig& cfg);
void ensureAppDirectories(const AppConfig& cfg);
std::string loadSavedActiveUserId();
void saveActiveUserId(const std::string& userId);
