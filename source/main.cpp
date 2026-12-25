#include "config.hpp"
#include "ui_nso.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <switch.h>

static void showSplashScreen(SDL_Renderer* renderer) {
    SDL_Surface* surf = IMG_Load("romfs:/splash.png");
    if (!surf) return;

    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    SDL_FreeSurface(surf);
    if (!tex) return;

    Uint32 start = SDL_GetTicks();
    while (SDL_GetTicks() - start < 1500) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_CONTROLLERBUTTONDOWN || ev.type == SDL_QUIT) {
                SDL_DestroyTexture(tex);
                return;
            }
        }
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, tex, nullptr, nullptr);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    SDL_DestroyTexture(tex);
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    romfsInit();
    socketInitializeDefault();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        socketExit();
        romfsExit();
        return 1;
    }

    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    TTF_Init();

    SDL_Window* window = SDL_CreateWindow(
        "Game Boy Advance - Nintendo Classics",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1280,
        720,
        SDL_WINDOW_SHOWN
    );

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );

    // Open Switch Joy-Con / Pro Controller
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            SDL_GameControllerOpen(i);
        }
    }

    AppConfig config;
    std::string savedUid = loadSavedActiveUserId();
    if (!savedUid.empty()) {
        config.activeUserId = savedUid;
    }
    loadConfig(config);
    ensureAppDirectories(config);

    showSplashScreen(renderer);
    runNsoMenu(renderer, config);

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
    socketExit();
    romfsExit();

    return 0;
}
