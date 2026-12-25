#include "retroachievements.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>

struct OfflineGameRecord {
    std::string key;
    std::string title;
    uint32_t mask = 0;
    uint32_t playSeconds = 0;
};

static std::string sanitizeKey(const std::string& raw) {
    std::string out;
    for (char c : raw) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            out += c;
        } else if (c == ' ') {
            out += '_';
        }
    }
    return out.empty() ? "GBA_GAME" : out;
}

static std::map<std::string, OfflineGameRecord> loadOfflineRecords(const std::string& path) {
    std::map<std::string, OfflineGameRecord> records;
    std::ifstream in(path);
    if (!in.is_open()) return records;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) parts.push_back(item);
        if (parts.size() < 4) continue;

        OfflineGameRecord rec;
        rec.key = parts[0];
        rec.title = parts[1];
        rec.mask = static_cast<uint32_t>(std::stoul(parts[2]));
        rec.playSeconds = static_cast<uint32_t>(std::stoul(parts[3]));
        records[rec.key] = std::move(rec);
    }
    return records;
}

static void saveOfflineRecords(const std::string& path, const std::map<std::string, OfflineGameRecord>& records) {
    std::ofstream out(path);
    if (!out.is_open()) return;
    for (const auto& kv : records) {
        const auto& r = kv.second;
        out << r.key << "|" << r.title << "|" << r.mask << "|" << r.playSeconds << "\n";
    }
}

struct OffTrophyDef {
    const char* title;
    const char* desc;
    int pts;
    TrophyTier tier;
};

static const OffTrophyDef kOfflineDefs[12] = {
    {"Primeira Partida",      "Inicie o jogo pela primeira vez (3 segundos).",              5,  TrophyTier::Bronze},
    {"Aquecendo os Motores",  "Jogue este classico por 2 minutos.",                         5,  TrophyTier::Bronze},
    {"Sessao Rapida",         "Jogue este classico por 5 minutos.",                         10, TrophyTier::Bronze},
    {"Explorador Dedicado",   "Jogue este classico por 10 minutos no total.",               10, TrophyTier::Bronze},
    {"Primeiro Registro",     "Salve um Ponto de Suspensao no menu (ZL + ZR).",             15, TrophyTier::Silver},
    {"Aventureiro",           "Jogue este classico por 15 minutos no total.",               15, TrophyTier::Silver},
    {"Estilo Retro",          "Altere o filtro de tela no menu de suspensao.",              15, TrophyTier::Silver},
    {"Maratonista GBA",       "Jogue este classico por 30 minutos no total.",               25, TrophyTier::Gold},
    {"Veterano Portatil",     "Jogue este classico por 1 hora no total.",                   25, TrophyTier::Gold},
    {"Mestre do Classico",    "Jogue este classico por 2 horas no total.",                  30, TrophyTier::Gold},
    {"Colecionador Dedicado", "Jogue este classico por 3 horas no total.",                  35, TrophyTier::Gold},
    {"Platina: Lenda GBA",    "Desbloqueie todos os 11 trofeus anteriores deste jogo!",     50, TrophyTier::Platinum}
};

bool raLoadOfflineSummary(const std::string& trophiesPath, const std::string& userLabel, RaUserSummary& outSummary) {
    outSummary = RaUserSummary{};
    outSummary.username = userLabel.empty() ? "Jogador" : userLabel;
    auto records = loadOfflineRecords(trophiesPath);

    for (const auto& kv : records) {
        const auto& r = kv.second;
        RaGameProgress gp;
        gp.title = r.title;
        gp.romKey = r.key;
        gp.totalCount = 12;
        gp.totalPoints = 235;

        for (int i = 0; i < 12; ++i) {
            if (r.mask & (1u << i)) {
                gp.earnedCount++;
                gp.earnedPoints += kOfflineDefs[i].pts;
                outSummary.totalPoints += kOfflineDefs[i].pts;
                if (kOfflineDefs[i].tier == TrophyTier::Platinum) outSummary.platinumCount++;
                else if (kOfflineDefs[i].tier == TrophyTier::Gold) outSummary.goldCount++;
                else if (kOfflineDefs[i].tier == TrophyTier::Silver) outSummary.silverCount++;
                else outSummary.bronzeCount++;
            }
        }
        gp.percent = (gp.earnedCount * 100) / gp.totalCount;
        gp.mastered = (gp.earnedCount == gp.totalCount);
        outSummary.games.push_back(std::move(gp));
    }

    std::sort(outSummary.games.begin(), outSummary.games.end(), [](const RaGameProgress& a, const RaGameProgress& b) {
        return a.percent > b.percent;
    });

    outSummary.loaded = true;
    return true;
}

bool raGetGameAchievements(const RaGameProgress& game, const AppConfig& cfg, std::vector<RaAchievementDetail>& outList) {
    outList.clear();
    auto records = loadOfflineRecords(cfg.trophiesPath);
    uint32_t mask = 0;
    auto it = records.find(game.romKey);
    if (it != records.end()) mask = it->second.mask;

    for (int i = 0; i < 12; ++i) {
        RaAchievementDetail d;
        d.title = kOfflineDefs[i].title;
        d.description = kOfflineDefs[i].desc;
        d.points = kOfflineDefs[i].pts;
        d.tier = kOfflineDefs[i].tier;
        d.unlocked = (mask & (1u << i)) != 0;
        outList.push_back(std::move(d));
    }
    return true;
}

RaSession::~RaSession() {
    endGame();
}

void RaSession::pushPopup(const std::string& title, const std::string& desc, int points, TrophyTier tier) {
    RaPopup p;
    p.title = title;
    p.description = desc;
    p.points = points;
    p.tier = tier;
    p.startTicks = SDL_GetTicks();
    popups.push_back(std::move(p));
}

void RaSession::beginGame(struct mCore* mcore, const std::string& /*romPath*/, const std::string& gameTitle, const AppConfig& cfg) {
    endGame();

    core = mcore;
    trophiesPath = cfg.trophiesPath;
    currentTitle = gameTitle;
    currentRomKey = sanitizeKey(gameTitle);
    sessionStartTicks = SDL_GetTicks();
    lastSecondTicks = sessionStartTicks;
    active = true;

    auto records = loadOfflineRecords(trophiesPath);
    auto it = records.find(currentRomKey);
    if (it != records.end()) {
        unlockedMask = it->second.mask;
        totalPlaySeconds = it->second.playSeconds;
    } else {
        unlockedMask = 0;
        totalPlaySeconds = 0;
        records[currentRomKey] = {currentRomKey, currentTitle, 0, 0};
        saveOfflineRecords(trophiesPath, records);
    }
}

static void checkAndAwardOffline(RaSession& sess, uint32_t bit) {
    if (sess.unlockedMask & (1u << bit)) return;
    sess.unlockedMask |= (1u << bit);
    sess.pushPopup(kOfflineDefs[bit].title, kOfflineDefs[bit].desc, kOfflineDefs[bit].pts, kOfflineDefs[bit].tier);

    auto records = loadOfflineRecords(sess.trophiesPath);
    records[sess.currentRomKey] = {sess.currentRomKey, sess.currentTitle, sess.unlockedMask, sess.totalPlaySeconds};
    saveOfflineRecords(sess.trophiesPath, records);

    if ((sess.unlockedMask & 0x7FF) == 0x7FF && !(sess.unlockedMask & (1u << 11))) {
        sess.unlockedMask |= (1u << 11);
        sess.pushPopup(kOfflineDefs[11].title, sess.currentTitle + " 100%!", kOfflineDefs[11].pts, TrophyTier::Platinum);
        records[sess.currentRomKey] = {sess.currentRomKey, sess.currentTitle, sess.unlockedMask, sess.totalPlaySeconds};
        saveOfflineRecords(sess.trophiesPath, records);
    }
}

void RaSession::notifySaveTriggered() {
    if (!active) return;
    checkAndAwardOffline(*this, 4);
}

void RaSession::notifyFilterChanged() {
    if (!active) return;
    checkAndAwardOffline(*this, 6);
}

void RaSession::doFrame() {
    if (!active) return;

    Uint32 now = SDL_GetTicks();
    if (now - lastSecondTicks >= 1000) {
        Uint32 deltaSec = (now - lastSecondTicks) / 1000;
        lastSecondTicks += deltaSec * 1000;
        totalPlaySeconds += deltaSec;

        if (now - sessionStartTicks >= 3000) checkAndAwardOffline(*this, 0);
        if (totalPlaySeconds >= 120)       checkAndAwardOffline(*this, 1);
        if (totalPlaySeconds >= 300)       checkAndAwardOffline(*this, 2);
        if (totalPlaySeconds >= 600)       checkAndAwardOffline(*this, 3);
        if (totalPlaySeconds >= 900)       checkAndAwardOffline(*this, 5);
        if (totalPlaySeconds >= 1800)      checkAndAwardOffline(*this, 7);
        if (totalPlaySeconds >= 3600)      checkAndAwardOffline(*this, 8);
        if (totalPlaySeconds >= 7200)      checkAndAwardOffline(*this, 9);
        if (totalPlaySeconds >= 10800)     checkAndAwardOffline(*this, 10);
    }
}

void RaSession::endGame() {
    if (active && !currentRomKey.empty()) {
        auto records = loadOfflineRecords(trophiesPath);
        records[currentRomKey] = {currentRomKey, currentTitle, unlockedMask, totalPlaySeconds};
        saveOfflineRecords(trophiesPath, records);
    }
    core = nullptr;
    active = false;
    popups.clear();
}

void RaSession::renderPopups(SDL_Renderer* renderer, TTF_Font* font, TTF_Font* smallFont, SDL_Texture* const trophyIcons[4]) {
    if (popups.empty()) return;

    Uint32 now = SDL_GetTicks();
    const Uint32 duration = 4500;
    while (!popups.empty() && now - popups.front().startTicks > duration) {
        popups.erase(popups.begin());
    }
    if (popups.empty()) return;

    const RaPopup& p = popups.front();
    Uint32 elapsed = now - p.startTicks;

    float t = 1.0f;
    if (elapsed < 350) t = static_cast<float>(elapsed) / 350.0f;
    else if (elapsed > duration - 350) t = static_cast<float>(duration - elapsed) / 350.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    int cardW = 420;
    int cardH = 92;
    int targetX = 1280 - cardW - 24;
    int x = 1280 - static_cast<int>((1280 - targetX) * t);
    int y = 26;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_Rect card{x, y, cardW, cardH};
    SDL_SetRenderDrawColor(renderer, 22, 24, 30, 240);
    SDL_RenderFillRect(renderer, &card);

    SDL_Color tierColor{205, 127, 50, 255};
    const char* tierLabel = "TROFEU DE BRONZE";
    if (p.tier == TrophyTier::Silver) {
        tierColor = {192, 200, 212, 255};
        tierLabel = "TROFEU DE PRATA";
    } else if (p.tier == TrophyTier::Gold) {
        tierColor = {255, 206, 60, 255};
        tierLabel = "TROFEU DE OURO";
    } else if (p.tier == TrophyTier::Platinum) {
        tierColor = {120, 210, 255, 255};
        tierLabel = "TROFEU DE PLATINA";
    }

    SDL_SetRenderDrawColor(renderer, tierColor.r, tierColor.g, tierColor.b, 255);
    SDL_Rect strip{x, y, 6, cardH};
    SDL_RenderFillRect(renderer, &strip);

    SDL_Rect iconBox{x + 20, y + 18, 54, 54};
    SDL_SetRenderDrawColor(renderer, 36, 40, 50, 255);
    SDL_RenderFillRect(renderer, &iconBox);
    SDL_SetRenderDrawColor(renderer, tierColor.r, tierColor.g, tierColor.b, 255);
    SDL_RenderDrawRect(renderer, &iconBox);

    int tIdx = static_cast<int>(p.tier);
    if (trophyIcons && tIdx >= 0 && tIdx < 4 && trophyIcons[tIdx]) {
        SDL_Rect tDst{x + 23, y + 21, 48, 48};
        SDL_RenderCopy(renderer, trophyIcons[tIdx], nullptr, &tDst);
    }

    SDL_SetRenderDrawColor(renderer, 95, 100, 115, 220);
    SDL_RenderDrawRect(renderer, &card);

    auto drawStr = [&](TTF_Font* f, const std::string& txt, int tx, int ty, SDL_Color col) {
        if (!f || txt.empty()) return;
        SDL_Surface* s = TTF_RenderUTF8_Blended(f, txt.c_str(), col);
        if (!s) return;
        SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, s);
        if (tex) {
            SDL_Rect dst{tx, ty, std::min(s->w, cardW - 102), s->h};
            SDL_RenderCopy(renderer, tex, nullptr, &dst);
            SDL_DestroyTexture(tex);
        }
        SDL_FreeSurface(s);
    };

    drawStr(smallFont, std::string(tierLabel) + (p.points > 0 ? ("  +" + std::to_string(p.points) + " pts") : ""), x + 88, y + 16, tierColor);
    drawStr(font, p.title, x + 88, y + 40, {255, 255, 255, 255});
    drawStr(smallFont, p.description, x + 88, y + 66, {180, 185, 195, 255});
}
