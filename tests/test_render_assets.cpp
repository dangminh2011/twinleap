#include "twinleap/game/MenuState.hpp"
#include "twinleap/game/PlayState.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <cstdio>

namespace
{
bool backgroundCoversViewport(SDL_Surface *surface, const SDL_Rect &view, int theme,
                              twinleap::Vec2 camera)
{
    for (int y = view.y; y < view.y + view.h; ++y)
        for (int x = view.x; x < view.x + view.w; ++x)
        {
            Uint8 red{}, green{}, blue{}, alpha{};
            if (!SDL_ReadSurfacePixel(surface, x, y, &red, &green, &blue, &alpha))
                return false;
            if ((red == 255 && green == 0 && blue == 255) || alpha != 255)
            {
                std::fprintf(stderr, "Background %d left a gap at (%d,%d), camera (%g,%g), view %dx%d\n",
                             theme, x, y, double(camera.x), double(camera.y), view.w, view.h);
                return false;
            }
        }
    return true;
}

bool checkBackgrounds(twinleap::Renderer &renderer, SDL_Renderer *software, SDL_Surface *surface)
{
    constexpr std::array<SDL_Rect, 2> views{{{0, 0, 480, 270}, {240, 30, 240, 240}}};
    constexpr std::array<twinleap::Vec2, 3> cameras{{{0, 0}, {-97.5f, -47.25f}, {3071.5f, 512.25f}}};
    for (int theme = 0; theme < 5; ++theme)
        for (const auto &view : views)
            for (const auto &camera : cameras)
            {
                // The sentinel exposes uncovered seams, including wraparound and split-view edges.
                renderer.viewport(nullptr);
                if (!SDL_SetRenderDrawColor(software, 255, 0, 255, 255) || !SDL_RenderClear(software))
                    return false;
                renderer.viewport(&view);
                renderer.camera = camera;
                renderer.background(theme);
                if (renderer.failed || !SDL_RenderPresent(software) ||
                    !backgroundCoversViewport(surface, view, theme, camera))
                    return false;
                if (view.w == 480 && camera.x == 0)
                {
                    const auto preview = "render-background-" + std::to_string(theme + 1) + ".bmp";
                    if (!SDL_SaveBMP(surface, preview.c_str()))
                        return false;
                }
                if (view.w == 240 && theme == 4 && camera.x > 3000 &&
                    !SDL_SaveBMP(surface, "render-background-split.bmp"))
                    return false;
            }
    renderer.viewport(nullptr);
    renderer.camera = {};
    return !renderer.failed;
}
} // namespace

int main(int argc, char **argv)
{
    if (argc != 2 || !SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy") || !SDL_Init(0))
        return 1;
    SDL_Surface *surface = SDL_CreateSurface(480, 270, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *software = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
    bool passed = software != nullptr;
    if (software)
    {
        twinleap::Renderer renderer(software);
        passed = renderer.assets.load(software) && checkBackgrounds(renderer, software, surface);
        constexpr std::array<const char *, 5> files{
            "01_first_steps.txt", "02_buttons.txt", "03_tower.txt", "04_gauntlet.txt", "05_last_ascent.txt"};
        for (std::size_t i = 0; passed && i < files.size(); ++i)
        {
            twinleap::PlayState game;
            std::string error;
            passed = game.load(std::string(argv[1]) + "/" + files[i], error);
            if (!passed)
            {
                std::fprintf(stderr, "%s\n", error.c_str());
                break;
            }
            game.time = 0.25f;
            game.render(renderer, true);
            for (int player = 0; player < 2; ++player)
                for (int state = 0; state < 4; ++state)
                    renderer.character(player, {float(40 + state * 55), float(60 + player * 30), 12, 14},
                                       state == 1 ? 100.f : 0.f, state == 2 ? -100.f : 100.f,
                                       state < 2, player == 0 ? 1 : -1, 0.25f, state == 0);
            passed = !renderer.failed && SDL_RenderPresent(software);
            if (passed)
            {
                const auto preview = "render-preview-" + std::to_string(i + 1) + ".bmp";
                passed = SDL_SaveBMP(surface, preview.c_str());
            }
        }
        if (passed)
        {
            twinleap::Sfx sfx;
            twinleap::PlayState game;
            std::string error;
            passed = game.load(std::string(argv[1]) + "/05_last_ascent.txt", error);
            if (passed)
            {
                game.players[0].pos = {49 * 16.f + 2, 226};
                game.players[1].pos = {144 * 16.f + 2, 226};
                game.update({}, 0, sfx);
                game.render(renderer, false);
                SDL_Rect viewport{};
                Uint8 red{}, green{}, blue{}, alpha{};
                passed = !renderer.failed && SDL_RenderPresent(software) &&
                         SDL_GetRenderViewport(software, &viewport) &&
                         viewport.x == 0 && viewport.y == 0 && viewport.w == 480 && viewport.h == 270 &&
                         SDL_ReadSurfacePixel(surface, 239, 100, &red, &green, &blue, &alpha) &&
                         red == 20 && green == 23 && blue == 43 &&
                         SDL_SaveBMP(surface, "render-preview-split.bmp");
                // Stay split near the threshold, then merge when both players are close.
                game.players[0].pos.y = game.players[1].pos.y = 160;
                game.players[1].pos.x = game.players[0].pos.x + 350;
                game.update({}, 0, sfx);
                game.render(renderer, false);
                passed = passed && SDL_RenderPresent(software) &&
                         SDL_ReadSurfacePixel(surface, 239, 100, &red, &green, &blue, &alpha) &&
                         red == 20 && green == 23 && blue == 43;
                game.players[1].pos.x = game.players[0].pos.x + 100;
                game.update({}, 0, sfx);
                game.render(renderer, false);
                passed = passed && !renderer.failed && SDL_RenderPresent(software) &&
                         SDL_ReadSurfacePixel(surface, 239, 100, &red, &green, &blue, &alpha) &&
                         !(red == 20 && green == 23 && blue == 43);
            }
        }
        if (passed)
        {
            renderer.camera = {};
            renderer.background();
            twinleap::PlayState game;
            twinleap::MenuState::render(renderer, twinleap::Screen::Menu, 0, {}, game);
            passed = !renderer.failed && SDL_RenderPresent(software);
        }
    }
    if (!passed)
        std::fprintf(stderr, "Render assets: %s\n", SDL_GetError());
    if (software)
        SDL_DestroyRenderer(software);
    if (surface)
        SDL_DestroySurface(surface);
    SDL_Quit();
    return passed ? 0 : 1;
}
