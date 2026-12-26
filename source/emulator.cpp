#include "emulator.hpp"
#include "retroachievements.hpp"

#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" {
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/serialize.h>
#include <mgba/core/blip_buf.h>
#include <mgba/gba/interface.h>
#include <mgba/internal/gba/input.h>
#include <mgba-util/vfs.h>
}

static constexpr int GBA_W = 240;
static constexpr int GBA_H = 160;
static constexpr int SCREEN_W = 1280;
static constexpr int SCREEN_H = 720;

// SDL2 GameController uses Xbox positional layout by default:
// Right = BUTTON_B -> Physical Switch A
// Bottom = BUTTON_A -> Physical Switch B
// Top = BUTTON_Y -> Physical Switch X
// Left = BUTTON_X -> Physical Switch Y
static constexpr SDL_GameControllerButton SWITCH_BTN_A = SDL_CONTROLLER_BUTTON_B;
static constexpr SDL_GameControllerButton SWITCH_BTN_B = SDL_CONTROLLER_BUTTON_A;
static constexpr SDL_GameControllerButton SWITCH_BTN_X = SDL_CONTROLLER_BUTTON_Y;
static constexpr SDL_GameControllerButton SWITCH_BTN_Y = SDL_CONTROLLER_BUTTON_X;

static void drawDottedNsoBezel(SDL_Renderer* renderer, const SDL_Rect& gameRect) {
    // Black background
    SDL_SetRenderDrawColor(renderer, 12, 12, 14, 255);
    SDL_RenderClear(renderer);

    // Subtle dark dotted pattern on left and right sidebars (matching NSO GBA bezel)
    SDL_SetRenderDrawColor(renderer, 34, 36, 40, 255);
    for (int y = 8; y < SCREEN_H; y += 14) {
        for (int x = 8; x < gameRect.x - 6; x += 14) {
            SDL_Rect dot{x, y, 4, 4};
            SDL_RenderFillRect(renderer, &dot);
        }
        for (int x = gameRect.x + gameRect.w + 8; x < SCREEN_W - 6; x += 14) {
            SDL_Rect dot{x, y, 4, 4};
            SDL_RenderFillRect(renderer, &dot);
        }
    }

    // Left NSO player badge indicator
    SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
    SDL_Rect badge{22, 22, 42, 42};
    SDL_RenderFillRect(renderer, &badge);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDrawRect(renderer, &badge);

    // Right green Joy-Con connection pill (like NSO)
    SDL_SetRenderDrawColor(renderer, 0, 185, 80, 255);
    SDL_Rect joyPill{SCREEN_W - 58, 18, 40, 40};
    SDL_RenderFillRect(renderer, &joyPill);
}

static void drawPauseOverlay(
    SDL_Renderer* renderer,
    TTF_Font* font,
    int selectedIdx,
    const AppConfig& config,
    const std::string& statusMsg
) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 10, 10, 14, 210);
    SDL_Rect full{0, 0, SCREEN_W, SCREEN_H};
    SDL_RenderFillRect(renderer, &full);

    SDL_Rect panel{340, 130, 600, 460};
    SDL_SetRenderDrawColor(renderer, 28, 28, 34, 255);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
    SDL_Rect topBar{panel.x, panel.y, panel.w, 8};
    SDL_RenderFillRect(renderer, &topBar);

    const char* filterNames[] = {"CRT Leve (TV de Tubo)", "Original", "Pixel Perfect", "LCD Grid"};
    const char* bezelNames[] = {"NSO Classica", "GBA Azul", "GBA Roxo", "GBA Verde", "GBA Vermelho", "GBA Amarelo", "Sem Moldura"};
    std::string items[6] = {
        "Continuar Jogo",
        "Criar Ponto de Suspensao (Save State)",
        "Carregar Ponto de Suspensao",
        std::string("Filtro de Tela: ") + filterNames[static_cast<int>(config.filter) % 4],
        std::string("Moldura: ") + bezelNames[config.bezelMode % 7],
        "Voltar para Selecao de Jogos"
    };

    if (font) {
        SDL_Color white{255, 255, 255, 255};
        SDL_Color gray{180, 180, 190, 255};

        SDL_Surface* titleSurf = TTF_RenderUTF8_Blended(font, "Menu de Suspensao - GBA", white);
        if (titleSurf) {
            SDL_Texture* t = SDL_CreateTextureFromSurface(renderer, titleSurf);
            SDL_Rect dst{panel.x + 32, panel.y + 28, titleSurf->w, titleSurf->h};
            SDL_RenderCopy(renderer, t, nullptr, &dst);
            SDL_DestroyTexture(t);
            SDL_FreeSurface(titleSurf);
        }

        for (int i = 0; i < 6; ++i) {
            SDL_Rect row{panel.x + 28, panel.y + 92 + i * 54, panel.w - 56, 44};
            if (i == selectedIdx) {
                SDL_SetRenderDrawColor(renderer, 230, 0, 18, 255);
                SDL_RenderFillRect(renderer, &row);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                SDL_RenderDrawRect(renderer, &row);
            } else {
                SDL_SetRenderDrawColor(renderer, 44, 44, 52, 255);
                SDL_RenderFillRect(renderer, &row);
            }

            SDL_Surface* s = TTF_RenderUTF8_Blended(font, items[i].c_str(), i == selectedIdx ? white : gray);
            if (s) {
                SDL_Texture* t = SDL_CreateTextureFromSurface(renderer, s);
                SDL_Rect dst{row.x + 18, row.y + (row.h - s->h) / 2, s->w, s->h};
                SDL_RenderCopy(renderer, t, nullptr, &dst);
                SDL_DestroyTexture(t);
                SDL_FreeSurface(s);
            }
        }

        if (!statusMsg.empty()) {
            SDL_Surface* s = TTF_RenderUTF8_Blended(font, statusMsg.c_str(), SDL_Color{120, 235, 150, 255});
            if (s) {
                SDL_Texture* t = SDL_CreateTextureFromSurface(renderer, s);
                SDL_Rect dst{panel.x + 32, panel.y + panel.h - 42, s->w, s->h};
                SDL_RenderCopy(renderer, t, nullptr, &dst);
                SDL_DestroyTexture(t);
                SDL_FreeSurface(s);
            }
        }
    }
}

EmuExitReason runGbaEmulator(
    SDL_Renderer* renderer,
    const GbaGame& game,
    AppConfig& config,
    SDL_Texture* /*uiFontAtlas*/
) {
    struct mCore* core = mCoreCreate(mPLATFORM_GBA);
    if (!core) {
        return EmuExitReason::QuitToMenu;
    }

    core->init(core);
    mCoreInitConfig(core, nullptr);

    std::vector<uint32_t> videoBuffer(GBA_W * GBA_H, 0);
    core->setVideoBuffer(core, reinterpret_cast<color_t*>(videoBuffer.data()), GBA_W);
    core->setAudioBufferSize(core, 2048);

    if (!mCoreLoadFile(core, game.fullPath.c_str())) {
        mCoreConfigDeinit(&core->config);
        core->deinit(core);
        return EmuExitReason::QuitToMenu;
    }

    std::string savPath = config.savesDir + "/" + game.stem + ".sav";
    struct VFile* savFile = VFileOpen(savPath.c_str(), O_RDWR | O_CREAT);
    if (savFile) {
        core->loadSave(core, savFile);
    }

    core->reset(core);

    // Pre-baked lightweight CRT overlay texture (1080x720): scanlines + subtle phosphor mask + soft edge vignette
    SDL_Texture* crtTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 1080, 720);
    if (crtTex) {
        SDL_SetTextureBlendMode(crtTex, SDL_BLENDMODE_BLEND);
        std::vector<uint32_t> crtPixels(1080 * 720, 0);
        for (int y = 0; y < 720; ++y) {
            // Subtle scanline every 3 pixels (240p-like TV look on 720p)
            int yMod = y % 3;
            uint8_t scanAlpha = (yMod == 0) ? 72 : (yMod == 1 ? 18 : 0);
            float ny = (y - 360.0f) / 360.0f;
            for (int x = 0; x < 1080; ++x) {
                float nx = (x - 540.0f) / 540.0f;
                float dist2 = nx * nx + ny * ny;
                uint8_t vigAlpha = dist2 > 0.65f ? static_cast<uint8_t>(std::min(95.0f, (dist2 - 0.65f) * 85.0f)) : 0;

                // Subtle RGB aperture grille tint
                int xMod = x % 3;
                uint8_t r = (xMod == 0) ? 14 : 0;
                uint8_t g = (xMod == 1) ? 14 : 0;
                uint8_t b = (xMod == 2) ? 14 : 0;
                uint8_t a = static_cast<uint8_t>(std::min(255, static_cast<int>(scanAlpha) + static_cast<int>(vigAlpha)));
                crtPixels[y * 1080 + x] = (static_cast<uint32_t>(a) << 24) |
                                          (static_cast<uint32_t>(b) << 16) |
                                          (static_cast<uint32_t>(g) << 8) |
                                          static_cast<uint32_t>(r);
            }
        }
        SDL_UpdateTexture(crtTex, nullptr, crtPixels.data(), 1080 * sizeof(uint32_t));
    }

    // SDL2 Texture for GBA framebuffer (240x160)
    SDL_SetHint(
        SDL_HINT_RENDER_SCALE_QUALITY,
        (config.filter == ScreenFilter::Crt || config.filter == ScreenFilter::Original) ? "1" : "0"
    );
    SDL_Texture* gbaTex = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ABGR8888,
        SDL_TEXTUREACCESS_STREAMING,
        GBA_W,
        GBA_H
    );

    // SDL2 Audio device (48kHz stereo S16)
    SDL_AudioSpec want{}, have{};
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    SDL_AudioDeviceID audioDev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (audioDev) SDL_PauseAudioDevice(audioDev, 0);

    TTF_Font* pauseFont = TTF_OpenFont("romfs:/font.ttf", 22);
    TTF_Font* smallFont = TTF_OpenFont("romfs:/font.ttf", 16);
    std::string statePath = config.statesDir + "/" + game.stem + ".ss0";

    const char* bezelFiles[5] = {
        "romfs:/bezel_blue.png",
        "romfs:/bezel_purple.png",
        "romfs:/bezel_green.png",
        "romfs:/bezel_red.png",
        "romfs:/bezel_yellow.png"
    };
    SDL_Texture* bezelTex[5]{};
    for (int i = 0; i < 5; ++i) {
        if (SDL_Surface* bs = IMG_Load(bezelFiles[i])) {
            bezelTex[i] = SDL_CreateTextureFromSurface(renderer, bs);
            SDL_FreeSurface(bs);
        }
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

    RaSession raSession;
    raSession.beginGame(core, game.fullPath, game.displayName, config);

    bool running = true;
    bool paused = false;
    int pauseSel = 0;
    std::string statusMsg;
    EmuExitReason exitReason = EmuExitReason::QuitToMenu;

    std::vector<int16_t> audioSamples(4096 * 2);

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
                exitReason = EmuExitReason::QuitApp;
            } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                if (paused) {
                    switch (ev.cbutton.button) {
                        case SDL_CONTROLLER_BUTTON_DPAD_UP:
                            pauseSel = (pauseSel + 5) % 6;
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                            pauseSel = (pauseSel + 1) % 6;
                            break;
                        case SWITCH_BTN_B:
                            paused = false;
                            statusMsg.clear();
                            break;
                        case SWITCH_BTN_A:
                            if (pauseSel == 0) {
                                paused = false;
                                statusMsg.clear();
                            } else if (pauseSel == 1) {
                                struct VFile* vf = VFileOpen(statePath.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
                                if (vf && mCoreSaveStateNamed(core, vf, SAVESTATE_ALL)) {
                                    statusMsg = "Ponto de suspensao salvo!";
                                    raSession.notifySaveTriggered();
                                } else {
                                    statusMsg = "Erro ao salvar estado.";
                                }
                                if (vf) vf->close(vf);
                            } else if (pauseSel == 2) {
                                struct VFile* vf = VFileOpen(statePath.c_str(), O_RDONLY);
                                if (vf && mCoreLoadStateNamed(core, vf, SAVESTATE_ALL)) {
                                    statusMsg = "Ponto de suspensao carregado!";
                                    paused = false;
                                } else {
                                    statusMsg = "Nenhum ponto de suspensao encontrado.";
                                }
                                if (vf) vf->close(vf);
                            } else if (pauseSel == 3) {
                                int next = (static_cast<int>(config.filter) + 1) % 4;
                                config.filter = static_cast<ScreenFilter>(next);
                                saveConfig(config);
                                raSession.notifyFilterChanged();
                                // Recreate gbaTex with matching linear/nearest hint
                                SDL_DestroyTexture(gbaTex);
                                SDL_SetHint(
                                    SDL_HINT_RENDER_SCALE_QUALITY,
                                    (config.filter == ScreenFilter::Crt || config.filter == ScreenFilter::Original) ? "1" : "0"
                                );
                                gbaTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, GBA_W, GBA_H);
                            } else if (pauseSel == 4) {
                                config.bezelMode = (config.bezelMode + 1) % 7;
                                saveConfig(config);
                            } else if (pauseSel == 5) {
                                running = false;
                                exitReason = EmuExitReason::QuitToMenu;
                            }
                            break;
                    }
                }
            }
        }

        // Poll controller state for GBA & Pause Combo (ZL + ZR or Back + Start)
        SDL_GameController* pad = SDL_GameControllerOpen(0);
        if (pad) {
            bool zl = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000;
            bool zr = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000;
            static bool comboLatch = false;
            if (zl && zr) {
                if (!comboLatch) {
                    paused = !paused;
                    statusMsg.clear();
                    comboLatch = true;
                }
            } else {
                comboLatch = false;
            }

            if (!paused) {
                uint32_t keys = 0;
                if (SDL_GameControllerGetButton(pad, SWITCH_BTN_A)) keys |= (1 << GBA_KEY_A);
                if (SDL_GameControllerGetButton(pad, SWITCH_BTN_B)) keys |= (1 << GBA_KEY_B);
                if (SDL_GameControllerGetButton(pad, SWITCH_BTN_X)) keys |= (1 << GBA_KEY_A);
                if (SDL_GameControllerGetButton(pad, SWITCH_BTN_Y)) keys |= (1 << GBA_KEY_B);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) keys |= (1 << GBA_KEY_L);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) keys |= (1 << GBA_KEY_R);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START)) keys |= (1 << GBA_KEY_START);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK)) keys |= (1 << GBA_KEY_SELECT);

                int16_t lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
                int16_t ly = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) || ly < -14000) keys |= (1 << GBA_KEY_UP);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ly > 14000) keys |= (1 << GBA_KEY_DOWN);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || lx < -14000) keys |= (1 << GBA_KEY_LEFT);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || lx > 14000) keys |= (1 << GBA_KEY_RIGHT);

                core->setKeys(core, keys);
            }
        }

        if (!paused) {
            core->runFrame(core);
            raSession.doFrame();
            SDL_UpdateTexture(gbaTex, nullptr, videoBuffer.data(), GBA_W * sizeof(uint32_t));

            if (audioDev) {
                blip_t* left = core->getAudioChannel(core, 0);
                blip_t* right = core->getAudioChannel(core, 1);
                if (left && right) {
                    int avail = blip_samples_avail(left);
                    if (avail > 0) {
                        int count = std::min(avail, 4096);
                        std::vector<int16_t> lbuf(count), rbuf(count);
                        blip_read_samples(left, lbuf.data(), count, 0);
                        blip_read_samples(right, rbuf.data(), count, 0);
                        for (int i = 0; i < count; ++i) {
                            audioSamples[i * 2] = lbuf[i];
                            audioSamples[i * 2 + 1] = rbuf[i];
                        }
                        if (SDL_GetQueuedAudioSize(audioDev) < 48000 * 4 / 8) {
                            SDL_QueueAudio(audioDev, audioSamples.data(), count * 2 * sizeof(int16_t));
                        }
                    }
                }
            }
        }

        // Compute centered 3:2 GBA viewport
        SDL_Rect gameRect;
        bool isConsoleBezel = (config.bezelMode >= 1 && config.bezelMode <= 5 && bezelTex[config.bezelMode - 1] != nullptr);
        if (isConsoleBezel) {
            // Exact measured inner screen window of the 5 GBA console bezels (3:2 ratio)
            gameRect = {207, 71, 866, 577};
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
        } else {
            if (config.filter == ScreenFilter::PixelPerfect) {
                gameRect = {(SCREEN_W - 960) / 2, (SCREEN_H - 640) / 2, 960, 640};
            } else {
                gameRect = {(SCREEN_W - 1080) / 2, 0, 1080, 720};
            }
            if (config.bezelMode == 0) {
                drawDottedNsoBezel(renderer, gameRect);
            } else {
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
            }
        }

        SDL_RenderCopy(renderer, gbaTex, nullptr, &gameRect);

        if (config.filter == ScreenFilter::Crt && crtTex) {
            SDL_RenderCopy(renderer, crtTex, nullptr, &gameRect);
        } else if (config.filter == ScreenFilter::LcdGrid) {
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 45);
            for (int y = gameRect.y; y < gameRect.y + gameRect.h; y += 4) {
                SDL_RenderDrawLine(renderer, gameRect.x, y, gameRect.x + gameRect.w, y);
            }
        }

        if (isConsoleBezel) {
            SDL_RenderCopy(renderer, bezelTex[config.bezelMode - 1], nullptr, nullptr);
        }

        if (paused) {
            drawPauseOverlay(renderer, pauseFont, pauseSel, config, statusMsg);
        }
        if (config.trophyPopups) {
            raSession.renderPopups(renderer, pauseFont, smallFont, trophyIcons);
        }

        SDL_RenderPresent(renderer);
    }

    raSession.endGame();
    for (int i = 0; i < 4; ++i) {
        if (trophyIcons[i]) SDL_DestroyTexture(trophyIcons[i]);
    }
    for (int i = 0; i < 5; ++i) {
        if (bezelTex[i]) SDL_DestroyTexture(bezelTex[i]);
    }
    if (smallFont) TTF_CloseFont(smallFont);
    if (pauseFont) TTF_CloseFont(pauseFont);
    if (audioDev) SDL_CloseAudioDevice(audioDev);
    if (crtTex) SDL_DestroyTexture(crtTex);
    SDL_DestroyTexture(gbaTex);
    mCoreConfigDeinit(&core->config);
    core->deinit(core);

    return exitReason;
}
