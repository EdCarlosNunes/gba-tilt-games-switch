#pragma once

#include "config.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <cstdint>
#include <string>
#include <vector>

struct mCore;

enum class TrophyTier {
    Bronze = 0,
    Silver = 1,
    Gold = 2,
    Platinum = 3
};

struct RaAchievementDetail {
    std::string title;
    std::string description;
    int points = 0;
    TrophyTier tier = TrophyTier::Bronze;
    bool unlocked = false;
};

struct RaGameProgress {
    std::string title;
    std::string romKey;
    int earnedCount = 0;
    int totalCount = 0;
    int earnedPoints = 0;
    int totalPoints = 0;
    int percent = 0;
    bool mastered = false;
};

struct RaUserSummary {
    bool loaded = false;
    std::string username;
    int totalPoints = 0;
    int platinumCount = 0;
    int goldCount = 0;
    int silverCount = 0;
    int bronzeCount = 0;
    std::vector<RaGameProgress> games;
};

struct RaPopup {
    std::string title;
    std::string description;
    int points = 0;
    TrophyTier tier = TrophyTier::Bronze;
    Uint32 startTicks = 0;
};

// Loads locally saved offline trophy progress for the active Switch user.
bool raLoadOfflineSummary(const std::string& trophiesPath, const std::string& userLabel, RaUserSummary& outSummary);

// Builds the list of all trophies (unlocked + locked + descriptions) for a game.
bool raGetGameAchievements(const RaGameProgress& game, const AppConfig& cfg, std::vector<RaAchievementDetail>& outList);

// Manages an active in-game offline trophy session + PS5-style trophy pop-ups.
class RaSession {
public:
    RaSession() = default;
    ~RaSession();

    void beginGame(struct mCore* core, const std::string& romPath, const std::string& gameTitle, const AppConfig& cfg);
    void doFrame();
    void notifySaveTriggered();
    void notifyFilterChanged();
    void renderPopups(SDL_Renderer* renderer, TTF_Font* font, TTF_Font* smallFont, SDL_Texture* const trophyIcons[4]);
    void endGame();

    void pushPopup(const std::string& title, const std::string& desc, int points, TrophyTier tier);

    struct mCore* core = nullptr;
    std::vector<RaPopup> popups;
    bool active = false;

    std::string trophiesPath;
    std::string currentRomKey;
    std::string currentTitle;
    uint32_t unlockedMask = 0;
    uint32_t totalPlaySeconds = 0;
    Uint32 sessionStartTicks = 0;
    Uint32 lastSecondTicks = 0;
};
