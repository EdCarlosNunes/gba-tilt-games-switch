#pragma once

#include "rom_scanner.hpp"
#include <functional>
#include <string>
#include <vector>

struct SgdbCandidate {
    std::string gameName;
    std::string imageUrl;
};

// Downloads missing box art from Libretro Thumbnails and SteamGridDB API into coversDir.
int fetchMissingCovers(
    std::vector<GbaGame>& games,
    const std::string& coversDir,
    const std::string& apiKey,
    const std::function<void(int current, int total, const std::string& title)>& progressCb = nullptr
);

// Searches SteamGridDB manually for up to 5 matching game covers.
std::vector<SgdbCandidate> searchSteamGridDbCovers(const std::string& query, const std::string& apiKey);

// Downloads a cover image from a URL into outPath.
bool downloadCoverFromUrl(const std::string& url, const std::string& outPath);
