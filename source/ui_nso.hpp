#pragma once

#include "config.hpp"
#include "rom_scanner.hpp"
#include <SDL2/SDL.h>

// Runs the NSO-styled GBA launcher menu loop.
void runNsoMenu(SDL_Renderer* renderer, AppConfig& config);
