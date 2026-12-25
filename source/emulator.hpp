#pragma once

#include "config.hpp"
#include "rom_scanner.hpp"
#include <SDL2/SDL.h>
#include <string>

enum class EmuExitReason {
    QuitToMenu,
    QuitApp
};

// Runs the selected GBA ROM inside the NSO gameplay frame until the user exits back to menu.
EmuExitReason runGbaEmulator(
    SDL_Renderer* renderer,
    const GbaGame& game,
    AppConfig& config,
    SDL_Texture* uiFontAtlas = nullptr
);
