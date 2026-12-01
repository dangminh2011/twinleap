#include "twinleap/render/Renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace twinleap
{
void Renderer::viewport(const SDL_Rect *area)
{
    check(SDL_SetRenderViewport(r, area));
}
void Renderer::check(bool ok)
{
    if (!ok)
    {
        SDL_Log("Render: %s", SDL_GetError());
        failed = true;
    }
}
void Renderer::rect(Rect b, SDL_Color c, bool world)
{
    if (world)
    {
        b.x -= camera.x;
        b.y -= camera.y;
    }
    SDL_FRect f{b.x, b.y, b.w, b.h};
    check(SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a));
    check(SDL_RenderFillRect(r, &f));
}
void Renderer::line(Vec2 from, Vec2 to, SDL_Color c)
{
    check(SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a));
    check(SDL_RenderLine(r, from.x - camera.x, from.y - camera.y,
                        to.x - camera.x, to.y - camera.y));
}
void Renderer::text(float x, float y, const char *s, SDL_Color c)
{
    check(SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a));
    check(SDL_RenderDebugText(r, x, y, s));
}
void Renderer::centered(float y, const char *s)
{
    text((480 - float(std::strlen(s) * 8)) / 2, y, s);
}
void Renderer::sprite(Sprite image, Rect source, Rect destination, bool world, bool flip, Uint8 alpha)
{
    auto *texture = assets.get(image);
    if (!texture)
    {
        failed = true;
        return;
    }
    if (world)
    {
        destination.x = std::round(destination.x - camera.x);
        destination.y = std::round(destination.y - camera.y);
    }
    SDL_FRect src{source.x, source.y, source.w, source.h};
    SDL_FRect dst{destination.x, destination.y, destination.w, destination.h};
    check(SDL_SetTextureAlphaMod(texture, alpha));
    check(SDL_RenderTextureRotated(r, texture, &src, &dst, 0, nullptr,
                                  flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE));
}

void Renderer::character(int player, Rect hitbox, float velocityX, float velocityY, bool grounded,
                         int facing, float time, bool atExit)
{
    int state = grounded ? (std::abs(velocityX) > 5 ? 1 : 0) : (velocityY < 0 ? 2 : 3);
    if (atExit)
        state = 0;
    const int frame = state < 2 ? int(time * (state == 1 ? 12.f : 6.f)) % (state == 1 ? 8 : 4) : 0;
    auto image = static_cast<Sprite>(player * 4 + state);
    // The 32px cell includes transparent padding. Feet stay aligned with the physics hitbox.
    sprite(image, {float(frame * 32), 0, 32, 32},
           {hitbox.x - 6, hitbox.y + hitbox.h - 21, 24, 24}, true, facing < 0, atExit ? 140 : 255);
    const SDL_Color color = player == 0 ? SDL_Color{255, 138, 180, 255} : SDL_Color{80, 210, 255, 255};
    text(std::round(hitbox.x - camera.x - 2), std::round(hitbox.y - camera.y - 12), player == 0 ? "1" : "2", color);
}

void Renderer::terrain(int x, int y, bool top, bool left, bool right, int theme)
{
    const float atlasX = theme == 3 ? 192.f : 96.f;
    const float atlasY = theme == 1 || theme == 3 ? 64.f : theme == 2 ? 128.f : 0.f;
    const float column = left ? 0.f : right ? 32.f : 16.f;
    sprite(Sprite::Terrain, {atlasX + column, atlasY + (top ? 0.f : 16.f), 16, 16},
           {float(x * 16), float(y * 16), 16, 16});
}

void Renderer::backgroundLayer(Sprite image, int layer, float speed, float y, float width, Uint8 alpha)
{
    // Atlas rows are 544 x 160. Integer scaling keeps the distant art crisp.
    constexpr float period = 1088.f;
    const float scroll = std::round(camera.x * speed);
    const float start = -scroll - std::floor(-scroll / period) * period - period;
    for (float x = start; x < width; x += period)
        sprite(image, {0, float(layer * 160), 544, 160}, {x, y, period, 320}, false, false, alpha);
}

void Renderer::background(int theme)
{
    constexpr Sprite backgrounds[]{Sprite::BackgroundMeadow, Sprite::BackgroundForest, Sprite::BackgroundDusk,
                                   Sprite::BackgroundEmber, Sprite::BackgroundSummit};
    constexpr SDL_Color baseColors[]{{159, 195, 168, 255}, {177, 137, 93, 255}, {138, 91, 132, 255},
                                     {148, 101, 119, 255}, {128, 157, 184, 255}};
    theme = theme >= 0 && theme < 5 ? theme : 0;
    SDL_Rect area{};
    if (!SDL_GetRenderViewport(r, &area))
    {
        check(false);
        return;
    }
    const float width = float(area.w), height = float(area.h);
    rect({0, 0, width, height}, baseColors[theme], false);
    // Keep the landscape in frame when climbing, including the 240 x 240 split views.
    const float y = std::round((height - 320.f) * 0.5f - std::clamp(camera.y * 0.12f, -20.f, 20.f));
    const auto image = backgrounds[theme];
    backgroundLayer(image, 0, 0.06f, y, width);
    if (theme == 2 || theme == 4)
    {
        backgroundLayer(image, 1, 0.14f, y, width);
        backgroundLayer(image, 2, 0.25f, y, width);
        backgroundLayer(image, 3, 0.38f, y, width);
    }
    else
    {
        backgroundLayer(image, 1, 0.20f, y, width);
        backgroundLayer(image, 2, 0.38f, y, width);
    }
}
} // namespace twinleap
