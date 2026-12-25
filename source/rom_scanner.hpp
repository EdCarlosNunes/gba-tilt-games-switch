#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct GbaGame {
    std::string filename;     // e.g. "Mario Kart - Super Circuit (USA).gba"
    std::string stem;         // e.g. "Mario Kart - Super Circuit (USA)"
    std::string displayName;  // Cleaned name without region tags
    std::string fullPath;     // Full path to .gba file
    std::string coverPath;    // Resolved path to cover image (if exists)
    std::string gameTitle;    // 12-char internal GBA header title
    std::string gameCode;     // 4-char internal GBA game code (e.g. "AMKE")
    uint32_t crc32 = 0;
    bool hasCover = false;
};

std::vector<GbaGame> scanGbaRoms(const std::string& romsDir, const std::string& coversDir);
std::string resolveCoverPath(const GbaGame& game, const std::string& coversDir);
