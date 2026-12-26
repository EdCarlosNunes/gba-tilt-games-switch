#include "ui_nso.hpp"
#include "cover_fetcher.hpp"
#include "emulator.hpp"
#include "retroachievements.hpp"

#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <switch.h>
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>
#include <unordered_map>

static constexpr int SCREEN_W = 1280;
static constexpr int SCREEN_H = 720;
static constexpr int SIDEBAR_W = 106;
static constexpr int GRID_COLS = 5;
static constexpr int TILE_SIZE = 216;
static constexpr int TILE_GAP = 14;
static constexpr int GRID_START_X = SIDEBAR_W + 18;
static constexpr int GRID_START_Y = 18;

// SDL2 GameController uses Xbox positional layout by default:
// Right = BUTTON_B -> Physical Switch A
// Bottom = BUTTON_A -> Physical Switch B
// Top = BUTTON_Y -> Physical Switch X
// Left = BUTTON_X -> Physical Switch Y
static constexpr SDL_GameControllerButton SWITCH_BTN_A = SDL_CONTROLLER_BUTTON_B;
static constexpr SDL_GameControllerButton SWITCH_BTN_B = SDL_CONTROLLER_BUTTON_A;
static constexpr SDL_GameControllerButton SWITCH_BTN_X = SDL_CONTROLLER_BUTTON_Y;
static constexpr SDL_GameControllerButton SWITCH_BTN_Y = SDL_CONTROLLER_BUTTON_X;

static void drawThickRect(SDL_Renderer* r, SDL_Rect rect, int thickness) {
    for (int i = 0; i < thickness; ++i) {
        SDL_Rect b{rect.x - i, rect.y - i, rect.w + 2 * i, rect.h + 2 * i};
        SDL_RenderDrawRect(r, &b);
    }
}

static void drawText(
    SDL_Renderer* r,
    TTF_Font* font,
    const std::string& text,
    int x,
    int y,
    SDL_Color color,
    int maxWidth = 0
) {
    if (!font || text.empty()) return;
    SDL_Surface* surf = maxWidth > 0
        ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), color, maxWidth)
        : TTF_RenderUTF8_Blended(font, text.c_str(), color);
    if (!surf) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, surf);
    if (tex) {
        SDL_Rect dst{x, y, surf->w, surf->h};
        SDL_RenderCopy(r, tex, nullptr, &dst);
        SDL_DestroyTexture(tex);
    }
    SDL_FreeSurface(surf);
}

static bool isDirectoryPath(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

static std::vector<std::string> listSubdirectories(const std::string& path) {
    std::vector<std::string> dirs;
    DIR* dir = opendir(path.c_str());
    if (!dir) return dirs;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        std::string full = (path.back() == '/') ? (path + name) : (path + "/" + name);
        if (entry->d_type == DT_DIR || (entry->d_type == DT_UNKNOWN && isDirectoryPath(full))) {
            dirs.push_back(name);
        }
    }
    closedir(dir);
    std::sort(dirs.begin(), dirs.end());
    return dirs;
}

static std::string parentDir(const std::string& path) {
    if (path == "sdmc:/" || path == "sdmc:") return "sdmc:/";
    std::string p = path;
    while (p.size() > 6 && p.back() == '/') p.pop_back();
    size_t pos = p.find_last_of('/');
    if (pos == std::string::npos || pos < 6) return "sdmc:/";
    return p.substr(0, pos);
}

static bool openFolderPickerModal(
    SDL_Renderer* renderer,
    TTF_Font* font,
    TTF_Font* smallFont,
    std::string& selectedPath
) {
    std::string currentPath = selectedPath.empty() ? "sdmc:/" : selectedPath;
    std::vector<std::string> dirs = listSubdirectories(currentPath);
    int cursor = 0;
    int scroll = 0;
    const int maxVisible = 9;

    while (true) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) return false;
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (ev.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        if (!dirs.empty()) {
                            cursor = (cursor - 1 + static_cast<int>(dirs.size())) % static_cast<int>(dirs.size());
                            if (cursor < scroll) scroll = cursor;
                            if (cursor >= scroll + maxVisible) scroll = cursor - maxVisible + 1;
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        if (!dirs.empty()) {
                            cursor = (cursor + 1) % static_cast<int>(dirs.size());
                            if (cursor < scroll) scroll = cursor;
                            if (cursor >= scroll + maxVisible) scroll = cursor - maxVisible + 1;
                        }
                        break;
                    case SWITCH_BTN_A:
                        if (!dirs.empty()) {
                            std::string next = currentPath;
                            if (next.back() != '/') next += '/';
                            next += dirs[cursor];
                            currentPath = next;
                            dirs = listSubdirectories(currentPath);
                            cursor = 0;
                            scroll = 0;
                        }
                        break;
                    case SWITCH_BTN_B:
                        if (currentPath == "sdmc:/") {
                            return false;
                        }
                        currentPath = parentDir(currentPath);
                        dirs = listSubdirectories(currentPath);
                        cursor = 0;
                        scroll = 0;
                        break;
                    case SWITCH_BTN_Y:
                        selectedPath = currentPath;
                        return true;
                    case SWITCH_BTN_X:
                        return false;
                }
            }
        }

        // Render modal
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 12, 12, 16, 220);
        SDL_Rect full{0, 0, SCREEN_W, SCREEN_H};
        SDL_RenderFillRect(renderer, &full);

        SDL_Rect box{190, 70, 900, 580};
        SDL_SetRenderDrawColor(renderer, 30, 30, 36, 255);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
        SDL_Rect topBar{box.x, box.y, box.w, 8};
        SDL_RenderFillRect(renderer, &topBar);

        drawText(renderer, font, "Escolher Pasta das ROMs (.gba)", box.x + 28, box.y + 24, {255, 255, 255, 255});
        drawText(renderer, smallFont, "Pasta atual: " + currentPath, box.x + 28, box.y + 64, {255, 210, 120, 255}, 840);

        if (dirs.empty()) {
            drawText(renderer, font, "(Nenhuma subpasta aqui - pressione Y para selecionar esta pasta)", box.x + 40, box.y + 180, {180, 180, 190, 255});
        } else {
            for (int i = 0; i < maxVisible && (scroll + i) < static_cast<int>(dirs.size()); ++i) {
                int idx = scroll + i;
                SDL_Rect row{box.x + 28, box.y + 108 + i * 44, box.w - 56, 38};
                if (idx == cursor) {
                    SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
                    SDL_RenderFillRect(renderer, &row);
                    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                    SDL_RenderDrawRect(renderer, &row);
                } else {
                    SDL_SetRenderDrawColor(renderer, 46, 46, 54, 255);
                    SDL_RenderFillRect(renderer, &row);
                }
                drawText(renderer, smallFont, "[DIR] " + dirs[idx], row.x + 14, row.y + 8, {255, 255, 255, 255});
            }
        }

        drawText(renderer, smallFont, "(A) Abrir pasta   (B) Voltar   (Y) Selecionar ESTA pasta   (X) Cancelar", box.x + 28, box.y + box.h - 40, {220, 220, 230, 255});
        SDL_RenderPresent(renderer);
    }
}

static void drawSidebarIcon(SDL_Renderer* r, int idx, int cx, int cy, bool selected, bool active, SDL_Texture* trophyTex = nullptr, SDL_Texture* starTex = nullptr) {
    SDL_Rect box{cx - 32, cy - 32, 64, 64};
    if (selected) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        SDL_RenderFillRect(r, &box);
    } else if (active) {
        SDL_SetRenderDrawColor(r, 175, 0, 14, 255);
        SDL_RenderFillRect(r, &box);
    }

    SDL_Color fg = selected ? SDL_Color{230, 0, 18, 255} : SDL_Color{255, 255, 255, 255};
    SDL_SetRenderDrawColor(r, fg.r, fg.g, fg.b, 255);

    if (idx == 0) {
        // Folder icon (Escolher Pasta de ROMs)
        SDL_Rect tab{cx - 18, cy - 14, 16, 6};
        SDL_Rect body{cx - 18, cy - 8, 36, 22};
        SDL_RenderFillRect(r, &tab);
        SDL_RenderDrawRect(r, &body);
        SDL_Rect inner{cx - 16, cy - 6, 32, 18};
        SDL_RenderDrawRect(r, &inner);
    } else if (idx == 1) {
        // Favorites star icon
        if (starTex) {
            SDL_Rect dst{cx - 16, cy - 16, 32, 32};
            SDL_RenderCopy(r, starTex, nullptr, &dst);
        } else {
            SDL_Rect outer{cx - 14, cy - 14, 28, 28};
            SDL_RenderDrawRect(r, &outer);
        }
    } else if (idx == 2) {
        // Download covers (Globe/Sync)
        SDL_Rect outer{cx - 15, cy - 15, 30, 30};
        SDL_RenderDrawRect(r, &outer);
        SDL_RenderDrawLine(r, cx - 15, cy, cx + 15, cy);
        SDL_RenderDrawLine(r, cx, cy - 15, cx, cy + 15);
    } else if (idx == 3) {
        // Settings gear
        SDL_Rect outer{cx - 13, cy - 13, 26, 26};
        SDL_RenderDrawRect(r, &outer);
        SDL_Rect hole{cx - 5, cy - 5, 10, 10};
        SDL_RenderDrawRect(r, &hole);
    } else if (idx == 4) {
        // Pixel-art Trophy icon (RetroAchievements)
        if (trophyTex) {
            SDL_Rect dst{cx - 19, cy - 19, 38, 38};
            SDL_RenderCopy(r, trophyTex, nullptr, &dst);
        } else {
            SDL_Rect cup{cx - 13, cy - 15, 26, 18};
            SDL_RenderFillRect(r, &cup);
        }
    }
}

static bool promptSwitchKeyboard(const char* header, const char* initial, bool isPassword, std::string& outText) {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return false;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, header);
    if (initial && initial[0] != '\0') {
        swkbdConfigSetInitialText(&kbd, initial);
    }
    if (isPassword) {
        swkbdConfigSetType(&kbd, SwkbdType_Normal);
        swkbdConfigSetPasswordFlag(&kbd, true);
    }
    char buf[256]{};
    Result rc = swkbdShow(&kbd, buf, sizeof(buf));
    swkbdClose(&kbd);
    if (R_SUCCEEDED(rc)) {
        outText = buf;
        return true;
    }
    return false;
}

static void openGameTrophiesView(
    SDL_Renderer* renderer,
    TTF_Font* font,
    TTF_Font* smallFont,
    TTF_Font* tinyFont,
    RaGameProgress& game,
    const AppConfig& config,
    SDL_Texture* const trophyIcons[4]
) {
    std::vector<RaAchievementDetail> list;
    raGetGameAchievements(game, config, list);

    int scroll = 0;
    const int maxVisible = 6;

    while (true) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) return;
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (ev.cbutton.button) {
                    case SWITCH_BTN_B:
                        return;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        if (scroll > 0) scroll--;
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        if (scroll + maxVisible < static_cast<int>(list.size())) scroll++;
                        break;
                }
            }
        }

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 12, 12, 16, 235);
        SDL_Rect full{0, 0, SCREEN_W, SCREEN_H};
        SDL_RenderFillRect(renderer, &full);

        SDL_Rect box{120, 48, 1040, 624};
        SDL_SetRenderDrawColor(renderer, 26, 28, 35, 255);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
        SDL_Rect topBar{box.x, box.y, box.w, 8};
        SDL_RenderFillRect(renderer, &topBar);

        drawText(renderer, font, game.title + " (" + std::to_string(game.percent) + "%)", box.x + 28, box.y + 22, {255, 255, 255, 255}, 960);

        if (list.empty()) {
            drawText(renderer, font, "Nenhuma conquista encontrada para este jogo.", box.x + 28, box.y + 180, {180, 185, 195, 255});
        } else {
            for (int i = 0; i < maxVisible && (scroll + i) < static_cast<int>(list.size()); ++i) {
                const auto& ach = list[scroll + i];
                SDL_Rect row{box.x + 28, box.y + 78 + i * 82, box.w - 56, 72};
                SDL_SetRenderDrawColor(renderer, ach.unlocked ? 40 : 30, ach.unlocked ? 46 : 32, ach.unlocked ? 56 : 38, 255);
                SDL_RenderFillRect(renderer, &row);

                int tIdx = static_cast<int>(ach.tier);
                if (tIdx >= 0 && tIdx < 4 && trophyIcons[tIdx]) {
                    SDL_SetTextureAlphaMod(trophyIcons[tIdx], ach.unlocked ? 255 : 85);
                    SDL_Rect tDst{row.x + 14, row.y + 12, 48, 48};
                    SDL_RenderCopy(renderer, trophyIcons[tIdx], nullptr, &tDst);
                    SDL_SetTextureAlphaMod(trophyIcons[tIdx], 255);
                }

                SDL_Color titleCol = ach.unlocked ? SDL_Color{255, 230, 110, 255} : SDL_Color{165, 170, 180, 255};
                std::string hdr = ach.title + "  (" + std::to_string(ach.points) + " pts)  " + (ach.unlocked ? "[DESBLOQUEADO]" : "[BLOQUEADO]");
                drawText(renderer, smallFont, hdr, row.x + 76, row.y + 10, titleCol, 880);
                drawText(renderer, tinyFont, ach.description, row.x + 76, row.y + 40, {205, 210, 220, 255}, 880);
            }
        }

        drawText(renderer, smallFont, "(D-Pad) Rolar lista   (B) Voltar", box.x + 28, box.y + box.h - 38, {220, 220, 230, 255});
        SDL_RenderPresent(renderer);
    }
}

static void openAchievementsModal(
    SDL_Renderer* renderer,
    TTF_Font* font,
    TTF_Font* smallFont,
    TTF_Font* tinyFont,
    AppConfig& config,
    RaUserSummary& summary,
    const std::vector<GbaGame>& allGames,
    SDL_Texture* const trophyIcons[4]
) {
    int cursor = 0;
    int scroll = 0;
    const int maxVisible = 6;
    std::string statusMsg;

    std::unordered_map<std::string, SDL_Texture*> thumbCache;
    auto findGameCover = [&](const std::string& raTitle) -> SDL_Texture* {
        std::string lowerRa = raTitle;
        for (char& c : lowerRa) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (const auto& g : allGames) {
            if (!g.hasCover) continue;
            std::string lowerDisp = g.displayName;
            for (char& c : lowerDisp) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (lowerRa == lowerDisp || lowerRa.find(lowerDisp) != std::string::npos || lowerDisp.find(lowerRa) != std::string::npos) {
                auto it = thumbCache.find(g.coverPath);
                if (it != thumbCache.end()) return it->second;
                SDL_Surface* s = IMG_Load(g.coverPath.c_str());
                SDL_Texture* t = s ? SDL_CreateTextureFromSurface(renderer, s) : nullptr;
                if (s) SDL_FreeSurface(s);
                thumbCache[g.coverPath] = t;
                return t;
            }
        }
        return nullptr;
    };

    auto cleanupThumbs = [&]() {
        for (auto& kv : thumbCache) {
            if (kv.second) SDL_DestroyTexture(kv.second);
        }
        thumbCache.clear();
    };

    while (true) {
        if (cursor >= static_cast<int>(summary.games.size())) {
            cursor = std::max(0, static_cast<int>(summary.games.size()) - 1);
        }

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) { cleanupThumbs(); return; }
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (ev.cbutton.button) {
                    case SWITCH_BTN_B:
                        cleanupThumbs();
                        return;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        if (!summary.games.empty()) {
                            cursor = (cursor - 1 + static_cast<int>(summary.games.size())) % static_cast<int>(summary.games.size());
                            if (cursor < scroll) scroll = cursor;
                            if (cursor >= scroll + maxVisible) scroll = cursor - maxVisible + 1;
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        if (!summary.games.empty()) {
                            cursor = (cursor + 1) % static_cast<int>(summary.games.size());
                            if (cursor < scroll) scroll = cursor;
                            if (cursor >= scroll + maxVisible) scroll = cursor - maxVisible + 1;
                        }
                        break;
                    case SWITCH_BTN_A:
                        if (!summary.games.empty()) {
                            openGameTrophiesView(renderer, font, smallFont, tinyFont, summary.games[cursor], config, trophyIcons);
                        }
                        break;
                    case SWITCH_BTN_X: {
                        config.trophyPopups = !config.trophyPopups;
                        saveConfig(config);
                        statusMsg = config.trophyPopups
                            ? "Notificacoes de trofeu: LIGADAS"
                            : "Notificacoes de trofeu: DESLIGADAS";
                        break;
                    }
                    case SWITCH_BTN_Y: {
                        raLoadOfflineSummary(config.trophiesPath, summary.username, summary);
                        statusMsg = "Atualizado!";
                        break;
                    }
                }
            }
        }

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 12, 12, 16, 225);
        SDL_Rect full{0, 0, SCREEN_W, SCREEN_H};
        SDL_RenderFillRect(renderer, &full);

        SDL_Rect box{120, 48, 1040, 624};
        SDL_SetRenderDrawColor(renderer, 26, 28, 35, 255);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
        SDL_Rect topBar{box.x, box.y, box.w, 8};
        SDL_RenderFillRect(renderer, &topBar);

        drawText(renderer, font, "Conquistas & Trofeus", box.x + 28, box.y + 22, {255, 255, 255, 255});
        drawText(
            renderer,
            smallFont,
            std::string("Pop-up na tela: ") + (config.trophyPopups ? "Ligado" : "Desligado"),
            box.x + box.w - 270,
            box.y + 26,
            config.trophyPopups ? SDL_Color{120, 235, 150, 255} : SDL_Color{255, 140, 140, 255}
        );

        // Summary bar: Total Points + Platinum / Gold / Silver / Bronze pixel-art icons
        SDL_Rect sumBar{box.x + 28, box.y + 66, box.w - 56, 66};
        SDL_SetRenderDrawColor(renderer, 36, 39, 48, 255);
        SDL_RenderFillRect(renderer, &sumBar);

        if (summary.loaded) {
            drawText(renderer, font, summary.username + "  |  " + std::to_string(summary.totalPoints) + " pts", sumBar.x + 18, sumBar.y + 18, {255, 215, 70, 255});
            auto drawSumTier = [&](int sx, int tIdx, SDL_Color col, int count) {
                if (trophyIcons[tIdx]) {
                    SDL_Rect dst{sx, sumBar.y + 18, 28, 28};
                    SDL_RenderCopy(renderer, trophyIcons[tIdx], nullptr, &dst);
                }
                drawText(renderer, smallFont, std::to_string(count), sx + 34, sumBar.y + 22, col);
            };
            drawSumTier(sumBar.x + 440, 3, {120, 210, 255, 255}, summary.platinumCount);
            drawSumTier(sumBar.x + 560, 2, {255, 206, 60, 255}, summary.goldCount);
            drawSumTier(sumBar.x + 680, 1, {205, 212, 224, 255}, summary.silverCount);
            drawSumTier(sumBar.x + 800, 0, {205, 127, 50, 255}, summary.bronzeCount);
        }

        // Games progress list with cover thumbnail + percentage
        if (summary.games.empty()) {
            drawText(renderer, font, "Inicie qualquer jogo para comecar a ganhar trofeus!", box.x + 28, box.y + 200, {180, 185, 195, 255});
        } else {
            for (int i = 0; i < maxVisible && (scroll + i) < static_cast<int>(summary.games.size()); ++i) {
                int idx = scroll + i;
                const auto& gp = summary.games[idx];
                SDL_Rect row{box.x + 28, box.y + 146 + i * 68, box.w - 56, 58};
                if (idx == cursor) {
                    SDL_SetRenderDrawColor(renderer, 58, 62, 76, 255);
                    SDL_RenderFillRect(renderer, &row);
                    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                    SDL_RenderDrawRect(renderer, &row);
                } else {
                    SDL_SetRenderDrawColor(renderer, 38, 40, 48, 255);
                    SDL_RenderFillRect(renderer, &row);
                }

                // Game cover thumbnail
                SDL_Rect thumbRect{row.x + 8, row.y + 5, 48, 48};
                SDL_Texture* cov = findGameCover(gp.title);
                if (cov) {
                    SDL_RenderCopy(renderer, cov, nullptr, &thumbRect);
                } else {
                    SDL_SetRenderDrawColor(renderer, 54, 48, 96, 255);
                    SDL_RenderFillRect(renderer, &thumbRect);
                }

                SDL_Color titleCol = gp.mastered ? SDL_Color{120, 210, 255, 255} : SDL_Color{255, 255, 255, 255};
                drawText(renderer, smallFont, gp.title, row.x + 68, row.y + 18, titleCol, 500);

                std::string stats = std::to_string(gp.earnedCount) + "/" + std::to_string(gp.totalCount) + " (" + std::to_string(gp.percent) + "%)";
                drawText(renderer, smallFont, stats, row.x + 590, row.y + 18, {220, 225, 235, 255});

                SDL_Rect pBg{row.x + 760, row.y + 22, 195, 14};
                SDL_SetRenderDrawColor(renderer, 60, 62, 72, 255);
                SDL_RenderFillRect(renderer, &pBg);
                SDL_Rect pFill{pBg.x, pBg.y, (pBg.w * gp.percent) / 100, pBg.h};
                SDL_SetRenderDrawColor(renderer, gp.mastered ? 120 : 230, gp.mastered ? 210 : 0, gp.mastered ? 255 : 18, 255);
                SDL_RenderFillRect(renderer, &pFill);
            }
        }

        if (!statusMsg.empty()) {
            drawText(renderer, smallFont, statusMsg, box.x + 28, box.y + box.h - 68, {120, 235, 150, 255});
        }
        drawText(renderer, smallFont, "(A) Ver Trofeus   (X) Ligar/Desligar Pop-up   (Y) Atualizar   (B) Voltar", box.x + 28, box.y + box.h - 36, {220, 220, 230, 255});
        SDL_RenderPresent(renderer);
    }
}

struct CoverEntry {
    SDL_Texture* tex = nullptr;
    bool needsSpine = false;
};

static bool surfaceHasGbaSpine(SDL_Surface* s) {
    if (!s || s->w < 32 || s->h < 32) return false;
    SDL_Surface* conv = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);
    if (!conv) return false;

    const uint32_t* px = static_cast<const uint32_t*>(conv->pixels);
    int pitchPx = conv->pitch / 4;
    int sampleXStart = conv->w / 30;
    int sampleXEnd = conv->w / 10;
    int sampleYStart = conv->h / 4;
    int sampleYEnd = (conv->h * 3) / 4;

    uint64_t sum = 0;
    uint64_t count = 0;
    for (int y = sampleYStart; y < sampleYEnd; y += 4) {
        for (int x = sampleXStart; x < sampleXEnd; x += 2) {
            uint32_t c = px[y * pitchPx + x];
            uint8_t r = c & 0xFF;
            uint8_t g = (c >> 8) & 0xFF;
            uint8_t b = (c >> 16) & 0xFF;
            sum += (r + g + b) / 3;
            ++count;
        }
    }
    SDL_FreeSurface(conv);
    return count > 0 && (sum / count) > 170;
}

struct SwitchProfileEntry {
    std::string uidHex;
    std::string nickname;
    SDL_Texture* avatar = nullptr;
};

static std::string uidToHex(const AccountUid& uid) {
    char buf[33]{};
    std::snprintf(buf, sizeof(buf), "%016llx%016llx",
        static_cast<unsigned long long>(uid.uid[0]),
        static_cast<unsigned long long>(uid.uid[1]));
    return std::string(buf);
}

static std::vector<SwitchProfileEntry> loadAllSwitchProfiles(SDL_Renderer* renderer) {
    std::vector<SwitchProfileEntry> list;
    if (R_FAILED(accountInitialize(AccountServiceType_Application))) return list;

    AccountUid uids[8]{};
    s32 total = 0;
    if (R_SUCCEEDED(accountListAllUsers(uids, 8, &total)) && total > 0) {
        for (s32 i = 0; i < total; ++i) {
            if (!accountUidIsValid(&uids[i])) continue;
            SwitchProfileEntry entry;
            entry.uidHex = uidToHex(uids[i]);
            entry.nickname = "Usuario " + std::to_string(i + 1);

            AccountProfile profile{};
            if (R_SUCCEEDED(accountGetProfile(&profile, uids[i]))) {
                AccountProfileBase base{};
                if (R_SUCCEEDED(accountProfileGet(&profile, nullptr, &base))) {
                    if (base.nickname[0] != '\0') entry.nickname = base.nickname;
                }
                u32 imgSize = 0;
                if (R_SUCCEEDED(accountProfileGetImageSize(&profile, &imgSize)) && imgSize > 0 && imgSize < 1024 * 1024) {
                    std::vector<u8> buf(imgSize);
                    u32 actualSize = 0;
                    if (R_SUCCEEDED(accountProfileLoadImage(&profile, buf.data(), imgSize, &actualSize)) && actualSize > 0) {
                        SDL_RWops* rw = SDL_RWFromConstMem(buf.data(), static_cast<int>(actualSize));
                        if (rw) {
                            SDL_Surface* s = IMG_Load_RW(rw, 1);
                            if (s) {
                                entry.avatar = SDL_CreateTextureFromSurface(renderer, s);
                                SDL_FreeSurface(s);
                            }
                        }
                    }
                }
                accountProfileClose(&profile);
            }
            list.push_back(std::move(entry));
        }
    }

    accountExit();
    return list;
}

static bool openSwitchUserPickerModal(
    SDL_Renderer* renderer,
    TTF_Font* font,
    TTF_Font* smallFont,
    const std::string& currentUidHex,
    std::string& chosenUidHex
) {
    auto profiles = loadAllSwitchProfiles(renderer);
    auto cleanup = [&]() {
        for (auto& p : profiles) {
            if (p.avatar) SDL_DestroyTexture(p.avatar);
        }
    };

    if (profiles.empty()) {
        cleanup();
        return false;
    }

    int cursor = 0;
    for (int i = 0; i < static_cast<int>(profiles.size()); ++i) {
        if (profiles[i].uidHex == currentUidHex) { cursor = i; break; }
    }

    while (true) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) { cleanup(); return false; }
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (ev.cbutton.button) {
                    case SWITCH_BTN_B:
                        cleanup();
                        return false;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                        cursor = (cursor - 1 + static_cast<int>(profiles.size())) % static_cast<int>(profiles.size());
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                        cursor = (cursor + 1) % static_cast<int>(profiles.size());
                        break;
                    case SWITCH_BTN_A:
                        chosenUidHex = profiles[cursor].uidHex;
                        cleanup();
                        return true;
                }
            }
        }

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 12, 12, 16, 225);
        SDL_Rect full{0, 0, SCREEN_W, SCREEN_H};
        SDL_RenderFillRect(renderer, &full);

        SDL_Rect box{220, 120, 840, 480};
        SDL_SetRenderDrawColor(renderer, 28, 30, 38, 255);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
        SDL_Rect topBar{box.x, box.y, box.w, 8};
        SDL_RenderFillRect(renderer, &topBar);

        drawText(renderer, font, "Trocar Usuario do Switch (Saves e Trofeus Separados)", box.x + 28, box.y + 24, {255, 255, 255, 255});

        for (int i = 0; i < static_cast<int>(profiles.size()); ++i) {
            int col = i % 4;
            int row = i / 4;
            SDL_Rect card{box.x + 36 + col * 196, box.y + 84 + row * 170, 176, 152};
            if (i == cursor) {
                SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
                SDL_RenderFillRect(renderer, &card);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                drawThickRect(renderer, card, 3);
            } else {
                SDL_SetRenderDrawColor(renderer, 42, 45, 54, 255);
                SDL_RenderFillRect(renderer, &card);
            }

            SDL_Rect av{card.x + 44, card.y + 14, 88, 88};
            if (profiles[i].avatar) {
                SDL_RenderCopy(renderer, profiles[i].avatar, nullptr, &av);
            } else {
                SDL_SetRenderDrawColor(renderer, 80, 80, 95, 255);
                SDL_RenderFillRect(renderer, &av);
            }
            drawText(renderer, smallFont, profiles[i].nickname, card.x + 10, card.y + 114, {255, 255, 255, 255}, 156);
        }

        drawText(renderer, smallFont, "(A) Selecionar Usuario   (B) Voltar", box.x + 28, box.y + box.h - 40, {220, 220, 230, 255});
        SDL_RenderPresent(renderer);
    }
}

static bool openManualCoverSearchModal(
    SDL_Renderer* renderer,
    TTF_Font* font,
    TTF_Font* smallFont,
    GbaGame& game,
    const AppConfig& config
) {
    std::string query = game.displayName;
    if (!promptSwitchKeyboard("Buscar capa no SteamGridDB", query.c_str(), false, query) || query.empty()) {
        return false;
    }

    // Show searching banner
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 12, 12, 16, 215);
    SDL_Rect full{0, 0, SCREEN_W, SCREEN_H};
    SDL_RenderFillRect(renderer, &full);
    drawText(renderer, font, "Buscando '" + query + "' no SteamGridDB...", 340, 340, {255, 255, 255, 255});
    SDL_RenderPresent(renderer);

    auto results = searchSteamGridDbCovers(query, config.apiKey);
    if (results.empty()) {
        return false;
    }

    int cursor = 0;
    while (true) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) return false;
            if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (ev.cbutton.button) {
                    case SWITCH_BTN_B:
                        return false;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        cursor = (cursor - 1 + static_cast<int>(results.size())) % static_cast<int>(results.size());
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        cursor = (cursor + 1) % static_cast<int>(results.size());
                        break;
                    case SWITCH_BTN_A: {
                        std::string outPath = config.coversDir + "/" + game.stem + ".png";
                        if (downloadCoverFromUrl(results[cursor].imageUrl, outPath)) {
                            game.coverPath = outPath;
                            game.hasCover = true;
                            return true;
                        }
                        return false;
                    }
                }
            }
        }

        SDL_SetRenderDrawColor(renderer, 12, 12, 16, 230);
        SDL_RenderFillRect(renderer, &full);
        SDL_Rect box{240, 120, 800, 480};
        SDL_SetRenderDrawColor(renderer, 28, 30, 38, 255);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
        SDL_Rect topBar{box.x, box.y, box.w, 8};
        SDL_RenderFillRect(renderer, &topBar);

        drawText(renderer, font, "Resultados SteamGridDB: " + query, box.x + 28, box.y + 24, {255, 255, 255, 255}, 740);
        for (int i = 0; i < static_cast<int>(results.size()); ++i) {
            SDL_Rect row{box.x + 28, box.y + 84 + i * 64, box.w - 56, 54};
            if (i == cursor) {
                SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
                SDL_RenderFillRect(renderer, &row);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                SDL_RenderDrawRect(renderer, &row);
            } else {
                SDL_SetRenderDrawColor(renderer, 42, 45, 54, 255);
                SDL_RenderFillRect(renderer, &row);
            }
            drawText(renderer, smallFont, results[i].gameName, row.x + 16, row.y + 16, {255, 255, 255, 255}, 700);
        }
        drawText(renderer, smallFont, "(A) Baixar e Aplicar Capa   (B) Cancelar", box.x + 28, box.y + box.h - 40, {220, 220, 230, 255});
        SDL_RenderPresent(renderer);
    }
}

static SDL_Texture* loadSwitchUserAvatar(SDL_Renderer* renderer, const std::string& targetUidHex = "") {
    if (R_FAILED(accountInitialize(AccountServiceType_Application))) {
        return nullptr;
    }

    AccountUid uid{};
    bool hasUid = false;
    if (!targetUidHex.empty()) {
        AccountUid all[8]{};
        s32 total = 0;
        if (R_SUCCEEDED(accountListAllUsers(all, 8, &total))) {
            for (s32 i = 0; i < total; ++i) {
                if (uidToHex(all[i]) == targetUidHex) {
                    uid = all[i];
                    hasUid = true;
                    break;
                }
            }
        }
    }
    if (!hasUid) {
        hasUid = R_SUCCEEDED(accountGetPreselectedUser(&uid)) && accountUidIsValid(&uid);
    }
    if (!hasUid) {
        hasUid = R_SUCCEEDED(accountGetLastOpenedUser(&uid)) && accountUidIsValid(&uid);
    }
    if (!hasUid) {
        s32 total = 0;
        if (R_SUCCEEDED(accountListAllUsers(&uid, 1, &total)) && total > 0 && accountUidIsValid(&uid)) {
            hasUid = true;
        }
    }

    SDL_Texture* avatarTex = nullptr;
    if (hasUid) {
        AccountProfile profile{};
        if (R_SUCCEEDED(accountGetProfile(&profile, uid))) {
            u32 imgSize = 0;
            if (R_SUCCEEDED(accountProfileGetImageSize(&profile, &imgSize)) && imgSize > 0 && imgSize < 1024 * 1024) {
                std::vector<u8> buf(imgSize);
                u32 actualSize = 0;
                if (R_SUCCEEDED(accountProfileLoadImage(&profile, buf.data(), imgSize, &actualSize)) && actualSize > 0) {
                    SDL_RWops* rw = SDL_RWFromConstMem(buf.data(), static_cast<int>(actualSize));
                    if (rw) {
                        SDL_Surface* s = IMG_Load_RW(rw, 1);
                        if (s) {
                            avatarTex = SDL_CreateTextureFromSurface(renderer, s);
                            SDL_FreeSurface(s);
                        }
                    }
                }
            }
            accountProfileClose(&profile);
        }
    }

    accountExit();
    return avatarTex;
}

void runNsoMenu(SDL_Renderer* renderer, AppConfig& config) {
    TTF_Font* font = TTF_OpenFont("romfs:/font.ttf", 22);
    TTF_Font* smallFont = TTF_OpenFont("romfs:/font.ttf", 18);
    TTF_Font* tinyFont = TTF_OpenFont("romfs:/font.ttf", 14);
    SDL_Texture* userAvatarTex = loadSwitchUserAvatar(renderer, config.activeUserId);
    SDL_Texture* gbaSpineTex = nullptr;
    if (SDL_Surface* ss = IMG_Load("romfs:/gba_spine.png")) {
        gbaSpineTex = SDL_CreateTextureFromSurface(renderer, ss);
        SDL_FreeSurface(ss);
    }
    SDL_Texture* starTex = nullptr;
    if (SDL_Surface* st = IMG_Load("romfs:/icon_star.png")) {
        starTex = SDL_CreateTextureFromSurface(renderer, st);
        SDL_FreeSurface(st);
    }
    SDL_Texture* trophyIcons[4]{};
    const char* trophyFiles[4] = {
        "romfs:/trophy_bronze.png",
        "romfs:/trophy_silver.png",
        "romfs:/trophy_gold.png",
        "romfs:/trophy_platinum.png"
    };
    for (int i = 0; i < 4; ++i) {
        if (SDL_Surface* ts = IMG_Load(trophyFiles[i])) {
            trophyIcons[i] = SDL_CreateTextureFromSurface(renderer, ts);
            SDL_FreeSurface(ts);
        }
    }

    RaUserSummary raSummary;
    raLoadOfflineSummary(config.trophiesPath, "Jogador", raSummary);

    std::vector<GbaGame> allGames = scanGbaRoms(config.romsDir, config.coversDir);
    if (allGames.empty()) {
        const char* candidates[] = {
            "sdmc:/switch/gba-nso/roms",
            "sdmc:/switch/gba-nso/ROMs",
            "sdmc:/roms/gba",
            "sdmc:/ROMs/GBA",
            "sdmc:/ROMs/gba",
            "sdmc:/roms",
            "sdmc:/ROMs",
            "sdmc:/switch/roms",
            "sdmc:/switch/ROMs",
            "sdmc:/GBA",
            "sdmc:/gba"
        };
        for (const char* cand : candidates) {
            if (config.romsDir == cand) continue;
            auto found = scanGbaRoms(cand, config.coversDir);
            if (!found.empty()) {
                config.romsDir = cand;
                saveConfig(config);
                allGames = std::move(found);
                break;
            }
        }
    }
    std::unordered_map<std::string, CoverEntry> coverCache;

    auto getVisibleGames = [&]() -> std::vector<GbaGame*> {
        std::vector<GbaGame*> list;
        for (auto& g : allGames) {
            if (!config.favoritesOnly || config.isFavorite(g.filename)) {
                list.push_back(&g);
            }
        }
        return list;
    };

    auto clearCoverCache = [&]() {
        for (auto& kv : coverCache) {
            if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
        }
        coverCache.clear();
    };

    auto getCoverEntry = [&](const GbaGame& g) -> CoverEntry {
        if (!g.hasCover) return {};
        auto it = coverCache.find(g.coverPath);
        if (it != coverCache.end()) return it->second;
        SDL_Surface* s = IMG_Load(g.coverPath.c_str());
        CoverEntry entry;
        if (s) {
            entry.needsSpine = !surfaceHasGbaSpine(s);
            entry.tex = SDL_CreateTextureFromSurface(renderer, s);
            SDL_FreeSurface(s);
        }
        coverCache[g.coverPath] = entry;
        return entry;
    };

    bool inSidebar = false;
    int sidebarIdx = 0; // -1: User Avatar, 0: Folder, 1: Favorites, 2: Fetch Covers, 3: Settings, 4: RetroAchievements
    int gridIdx = 0;
    int scrollRow = 0;
    std::string toastMsg;
    Uint32 toastExpire = 0;

    auto showToast = [&](const std::string& msg) {
        toastMsg = msg;
        toastExpire = SDL_GetTicks() + 3000;
    };

    auto runCoverFetchWithUi = [&]() {
        bool anyMissing = false;
        for (const auto& g : allGames) {
            if (!g.hasCover) { anyMissing = true; break; }
        }
        if (!anyMissing) return 0;

        int fetched = fetchMissingCovers(allGames, config.coversDir, config.apiKey, [&](int cur, int total, const std::string& title) {
            SDL_SetRenderDrawColor(renderer, 26, 26, 30, 255);
            SDL_RenderClear(renderer);
            SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
            SDL_Rect sidebar{0, 0, SIDEBAR_W, SCREEN_H};
            SDL_RenderFillRect(renderer, &sidebar);

            SDL_Rect box{260, 260, 760, 190};
            SDL_SetRenderDrawColor(renderer, 34, 34, 42, 255);
            SDL_RenderFillRect(renderer, &box);
            SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
            SDL_Rect topBar{box.x, box.y, box.w, 8};
            SDL_RenderFillRect(renderer, &topBar);

            drawText(renderer, font, "Buscando capas automaticamente...", box.x + 28, box.y + 30, {255, 255, 255, 255});
            drawText(renderer, smallFont, "(" + std::to_string(cur) + "/" + std::to_string(total) + ") " + title, box.x + 28, box.y + 78, {255, 210, 120, 255}, 700);

            SDL_Rect progBg{box.x + 28, box.y + 132, box.w - 56, 18};
            SDL_SetRenderDrawColor(renderer, 60, 60, 70, 255);
            SDL_RenderFillRect(renderer, &progBg);
            SDL_Rect progFill{progBg.x, progBg.y, (progBg.w * cur) / std::max(1, total), progBg.h};
            SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
            SDL_RenderFillRect(renderer, &progFill);

            SDL_RenderPresent(renderer);
        });
        clearCoverCache();
        return fetched;
    };

    if (config.autoFetchCovers && !allGames.empty()) {
        int got = runCoverFetchWithUi();
        if (got > 0) {
            showToast("Capas baixadas: " + std::to_string(got));
        }
    }

    bool running = true;
    while (running) {
        std::vector<GbaGame*> visible = getVisibleGames();
        if (gridIdx >= static_cast<int>(visible.size())) {
            gridIdx = std::max(0, static_cast<int>(visible.size()) - 1);
        }
        if (visible.empty()) {
            inSidebar = true;
        }

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (ev.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                        if (!inSidebar) {
                            if (gridIdx % GRID_COLS == 0) {
                                inSidebar = true;
                            } else {
                                gridIdx--;
                            }
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                        if (inSidebar && !visible.empty()) {
                            inSidebar = false;
                        } else if (!inSidebar && gridIdx + 1 < static_cast<int>(visible.size())) {
                            gridIdx++;
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        if (inSidebar) {
                            sidebarIdx = (sidebarIdx == -1) ? 4 : (sidebarIdx - 1);
                        } else if (gridIdx >= GRID_COLS) {
                            gridIdx -= GRID_COLS;
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        if (inSidebar) {
                            sidebarIdx = (sidebarIdx == 4) ? -1 : (sidebarIdx + 1);
                        } else if (gridIdx + GRID_COLS < static_cast<int>(visible.size())) {
                            gridIdx += GRID_COLS;
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                        if (!inSidebar && !visible.empty()) {
                            GbaGame& g = *visible[gridIdx];
                            if (openManualCoverSearchModal(renderer, font, smallFont, g, config)) {
                                clearCoverCache();
                                showToast("Capa atualizada para " + g.displayName + "!");
                            } else {
                                showToast("Nenhuma capa encontrada no SteamGridDB.");
                            }
                        }
                        break;
                    case SWITCH_BTN_Y:
                        if (!inSidebar && !visible.empty()) {
                            config.toggleFavorite(visible[gridIdx]->filename);
                            saveConfig(config);
                            showToast(config.isFavorite(visible[gridIdx]->filename) ? "Adicionado aos favoritos!" : "Removido dos favoritos.");
                        }
                        break;
                    case SWITCH_BTN_X: {
                        std::string picked = config.romsDir;
                        if (openFolderPickerModal(renderer, font, smallFont, picked)) {
                            config.romsDir = picked;
                            saveConfig(config);
                            clearCoverCache();
                            allGames = scanGbaRoms(config.romsDir, config.coversDir);
                            if (config.autoFetchCovers && !allGames.empty()) {
                                runCoverFetchWithUi();
                            }
                            gridIdx = 0;
                            scrollRow = 0;
                            inSidebar = allGames.empty();
                            showToast("Pasta carregada: " + std::to_string(allGames.size()) + " jogos encontrados!");
                        }
                        break;
                    }
                    case SWITCH_BTN_A:
                        if (inSidebar) {
                            if (sidebarIdx == -1) {
                                std::string chosenUid;
                                if (openSwitchUserPickerModal(renderer, font, smallFont, config.activeUserId, chosenUid)) {
                                    saveActiveUserId(chosenUid);
                                    setConfigUser(config, chosenUid);
                                    loadConfig(config);
                                    ensureAppDirectories(config);
                                    if (userAvatarTex) SDL_DestroyTexture(userAvatarTex);
                                    userAvatarTex = loadSwitchUserAvatar(renderer, config.activeUserId);
                                    raLoadOfflineSummary(config.trophiesPath, "Jogador", raSummary);
                                    showToast("Perfil trocado!");
                                }
                            } else if (sidebarIdx == 0) {
                                std::string picked = config.romsDir;
                                if (openFolderPickerModal(renderer, font, smallFont, picked)) {
                                    config.romsDir = picked;
                                    saveConfig(config);
                                    clearCoverCache();
                                    allGames = scanGbaRoms(config.romsDir, config.coversDir);
                                    gridIdx = 0;
                                    scrollRow = 0;
                                    inSidebar = allGames.empty();
                                    showToast("Pasta carregada: " + std::to_string(allGames.size()) + " jogos!");
                                }
                            } else if (sidebarIdx == 1) {
                                config.favoritesOnly = !config.favoritesOnly;
                                saveConfig(config);
                                gridIdx = 0;
                                scrollRow = 0;
                                showToast(config.favoritesOnly ? "Mostrando apenas favoritos" : "Mostrando todos os jogos");
                            } else if (sidebarIdx == 2) {
                                int count = runCoverFetchWithUi();
                                showToast("Capas baixadas: " + std::to_string(count));
                            } else if (sidebarIdx == 3) {
                                config.bezelMode = (config.bezelMode + 1) % 7;
                                saveConfig(config);
                                const char* bNames[] = {"NSO Classica", "GBA Azul", "GBA Roxo", "GBA Verde", "GBA Vermelho", "GBA Amarelo", "Sem Moldura"};
                                showToast(std::string("Moldura: ") + bNames[config.bezelMode]);
                            } else if (sidebarIdx == 4) {
                                openAchievementsModal(renderer, font, smallFont, tinyFont, config, raSummary, allGames, trophyIcons);
                            }
                        } else if (!visible.empty()) {
                            EmuExitReason res = runGbaEmulator(renderer, *visible[gridIdx], config);
                            raLoadOfflineSummary(config.trophiesPath, "Jogador", raSummary);
                            if (res == EmuExitReason::QuitApp) {
                                running = false;
                            }
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_START:
                        // Allow exiting app cleanly with + if needed
                        break;
                }
            }
        }

        // Keep selected row visible
        int currentRow = gridIdx / GRID_COLS;
        if (currentRow < scrollRow) scrollRow = currentRow;
        if (currentRow >= scrollRow + 3) scrollRow = currentRow - 2;

        // Background (dark NSO grid backdrop)
        SDL_SetRenderDrawColor(renderer, 26, 26, 30, 255);
        SDL_RenderClear(renderer);

        // Left Nintendo Red Sidebar
        SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
        SDL_Rect sidebar{0, 0, SIDEBAR_W, SCREEN_H};
        SDL_RenderFillRect(renderer, &sidebar);

        // Profile avatar badge top-left (selectable to switch Switch user!)
        SDL_Rect avatar{25, 36, 56, 56};
        if (userAvatarTex) {
            SDL_RenderCopy(renderer, userAvatarTex, nullptr, &avatar);
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            drawThickRect(renderer, avatar, (inSidebar && sidebarIdx == -1) ? 4 : 2);
        } else {
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            SDL_RenderFillRect(renderer, &avatar);
            SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
            SDL_Rect avatarInner{31, 42, 44, 44};
            SDL_RenderDrawRect(renderer, &avatarInner);
            drawText(renderer, smallFont, "P1", 42, 54, {230, 0, 18, 255});
            if (inSidebar && sidebarIdx == -1) {
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                drawThickRect(renderer, avatar, 4);
            }
        }

        // Trophy & Points compact card directly below user avatar
        SDL_SetRenderDrawColor(renderer, 165, 0, 14, 255);
        SDL_Rect trophyCard{10, 102, SIDEBAR_W - 20, 118};
        SDL_RenderFillRect(renderer, &trophyCard);
        drawText(renderer, tinyFont, std::to_string(raSummary.totalPoints) + " pts", 16, 108, {255, 225, 90, 255});

        auto drawMiniTrophy = [&](int ty, int tIdx, SDL_Color col, const std::string& label) {
            if (trophyIcons[tIdx]) {
                SDL_Rect dst{14, ty + 1, 16, 16};
                SDL_RenderCopy(renderer, trophyIcons[tIdx], nullptr, &dst);
            } else {
                SDL_SetRenderDrawColor(renderer, col.r, col.g, col.b, 255);
                SDL_Rect dot{16, ty + 4, 10, 10};
                SDL_RenderFillRect(renderer, &dot);
            }
            drawText(renderer, tinyFont, label, 34, ty, {255, 255, 255, 255});
        };
        drawMiniTrophy(130, 3, {120, 210, 255, 255}, std::to_string(raSummary.platinumCount));
        drawMiniTrophy(150, 2, {255, 206, 60, 255},  std::to_string(raSummary.goldCount));
        drawMiniTrophy(170, 1, {205, 212, 224, 255}, std::to_string(raSummary.silverCount));
        drawMiniTrophy(190, 0, {205, 127, 50, 255},  std::to_string(raSummary.bronzeCount));

        // Sidebar 5 action icons (bottom-left like NSO)
        const int iconStartY = 270;
        const int iconStep = 78;
        for (int i = 0; i < 5; ++i) {
            bool sel = inSidebar && (sidebarIdx == i);
            bool act = (i == 1 && config.favoritesOnly);
            drawSidebarIcon(renderer, i, SIDEBAR_W / 2, iconStartY + i * iconStep, sel, act, trophyIcons[2], starTex);
        }

        // Game Grid or Empty State
        if (visible.empty()) {
            if (!allGames.empty() && config.favoritesOnly) {
                drawText(renderer, font, "Nenhum jogo marcado como Favorito!", GRID_START_X + 60, 220, {255, 255, 255, 255});
                drawText(renderer, smallFont, "Voce tem " + std::to_string(allGames.size()) + " jogos na pasta, mas o filtro de Favoritos esta ativo.", GRID_START_X + 60, 270, {255, 210, 120, 255});
                drawText(renderer, smallFont, "Selecione o 2o icone na barra vermelha (Favoritos) para mostrar todos os jogos.", GRID_START_X + 60, 320, {200, 200, 210, 255});
            } else {
                drawText(renderer, font, "Nenhuma ROM (.gba ou .zip) encontrada nesta pasta!", GRID_START_X + 60, 220, {255, 255, 255, 255});
                drawText(renderer, smallFont, "Pasta atual: " + config.romsDir, GRID_START_X + 60, 270, {255, 210, 120, 255});
                drawText(renderer, smallFont, "Pressione (X) para escolher a pasta onde estao suas ROMs no cartao SD,", GRID_START_X + 60, 320, {200, 200, 210, 255});
                drawText(renderer, smallFont, "ou copie arquivos .gba / .zip pelo PC para a pasta acima.", GRID_START_X + 60, 352, {200, 200, 210, 255});
            }
        } else {
            int startIdx = scrollRow * GRID_COLS;
            int maxDraw = std::min(static_cast<int>(visible.size()) - startIdx, GRID_COLS * 3);

            for (int i = 0; i < maxDraw; ++i) {
                int idx = startIdx + i;
                int col = i % GRID_COLS;
                int row = i / GRID_COLS;

                int x = GRID_START_X + col * (TILE_SIZE + TILE_GAP);
                int y = GRID_START_Y + row * (TILE_SIZE + TILE_GAP);
                bool selected = (!inSidebar && idx == gridIdx);

                SDL_Rect tile{x, y, TILE_SIZE, TILE_SIZE};
                if (selected) {
                    tile.x -= 4;
                    tile.y -= 4;
                    tile.w += 8;
                    tile.h += 8;
                }

                CoverEntry cover = getCoverEntry(*visible[idx]);
                int spineW = (tile.w * 111) / 474; // exact aspect ratio of user's uploaded GBA spine
                int artOffset = spineW - 4;        // place cover right beside the spine so it is NEVER cut
                if (cover.tex) {
                    if (!cover.needsSpine) {
                        // Cover already has an old Libretro spine: draw cover and replace old spine with user's exact 3D spine
                        SDL_RenderCopy(renderer, cover.tex, nullptr, &tile);
                    } else {
                        // Full-bleed cover: shift right so ZERO artwork is cut off
                        SDL_Rect coverRect{tile.x + artOffset, tile.y, tile.w - artOffset, tile.h};
                        SDL_RenderCopy(renderer, cover.tex, nullptr, &coverRect);
                    }
                    if (gbaSpineTex) {
                        SDL_Rect spineRect{tile.x, tile.y, spineW, tile.h};
                        SDL_RenderCopy(renderer, gbaSpineTex, nullptr, &spineRect);
                    }
                } else {
                    // Clean GBA box placeholder
                    SDL_SetRenderDrawColor(renderer, 54, 48, 96, 255);
                    SDL_RenderFillRect(renderer, &tile);
                    if (gbaSpineTex) {
                        SDL_Rect spineRect{tile.x, tile.y, spineW, tile.h};
                        SDL_RenderCopy(renderer, gbaSpineTex, nullptr, &spineRect);
                    }
                    int textOffset = spineW + 8;
                    drawText(renderer, smallFont, visible[idx]->displayName, tile.x + textOffset, tile.y + 24, {255, 255, 255, 255}, tile.w - textOffset - 8);
                    drawText(renderer, smallFont, visible[idx]->gameCode, tile.x + textOffset, tile.y + tile.h - 34, {190, 190, 220, 255});
                }

                if (config.isFavorite(visible[idx]->filename)) {
                    if (starTex) {
                        SDL_Rect star{tile.x + tile.w - 30, tile.y + 6, 24, 24};
                        SDL_RenderCopy(renderer, starTex, nullptr, &star);
                    } else {
                        SDL_SetRenderDrawColor(renderer, 255, 210, 0, 255);
                        SDL_Rect star{tile.x + tile.w - 22, tile.y + 8, 14, 14};
                        SDL_RenderFillRect(renderer, &star);
                    }
                }

                if (selected) {
                    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                    drawThickRect(renderer, tile, 4);
                }
            }
        }

        // Bottom-right NSO translucent action bar (matching Image 1)
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 12, 12, 16, 215);
        SDL_Rect bar{450, SCREEN_H - 50, SCREEN_W - 450, 50};
        SDL_RenderFillRect(renderer, &bar);
        drawText(
            renderer,
            smallFont,
            inSidebar
                ? (sidebarIdx == -1 ? "(A) Trocar Usuario do Switch   (X) Pasta de ROMs" : "(A) Selecionar   (X) Pasta de ROMs")
                : "(Y) Favorito   (X) Pasta   (R) Buscar Capa   (A) Jogar",
            bar.x + 24,
            bar.y + 14,
            {255, 255, 255, 255}
        );

        // Toast notification
        if (!toastMsg.empty() && SDL_GetTicks() < toastExpire) {
            SDL_SetRenderDrawColor(renderer, 230, 0, 18, 240);
            SDL_Rect toast{GRID_START_X, SCREEN_H - 50, 400, 42};
            SDL_RenderFillRect(renderer, &toast);
            drawText(renderer, smallFont, toastMsg, toast.x + 14, toast.y + 10, {255, 255, 255, 255});
        }

        SDL_RenderPresent(renderer);
    }

    clearCoverCache();
    for (int i = 0; i < 4; ++i) {
        if (trophyIcons[i]) SDL_DestroyTexture(trophyIcons[i]);
    }
    if (starTex) SDL_DestroyTexture(starTex);
    if (userAvatarTex) SDL_DestroyTexture(userAvatarTex);
    if (gbaSpineTex) SDL_DestroyTexture(gbaSpineTex);
    if (tinyFont) TTF_CloseFont(tinyFont);
    if (smallFont) TTF_CloseFont(smallFont);
    if (font) TTF_CloseFont(font);
}
