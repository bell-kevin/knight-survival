// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#include "character_picker.h"
#include "character_art.h"

namespace
{
SDL_Surface *characterSurface(int id, int face, const std::string &assets)
{
    if (id != 0)
        return makeCharacterSurface(id, face);

    SDL_Surface *knight = SDL_LoadBMP((assets + "WhiteKnight/WhiteKnight_" + DIRECTIONS[face] + ".bmp").c_str());
    if (knight)
        SDL_SetColorKey(knight, SDL_TRUE, SDL_MapRGB(knight->format, 255, 255, 255));
    return knight;
}
}

void CharacterSprites::load(SDL_Renderer *renderer, const std::string &assets)
{
    for (int id = 0; id < CHARACTER_COUNT; ++id)
        for (int face = 0; face < 8; ++face)
            if (SDL_Surface *sprite = characterSurface(id, face, assets))
            {
                looks[id][face] = SDL_CreateTextureFromSurface(renderer, sprite);
                SDL_FreeSurface(sprite);
            }
}

void CharacterSprites::destroy()
{
    for (auto &outfit : looks)
        for (SDL_Texture *texture : outfit)
            SDL_DestroyTexture(texture);
}

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

EM_JS(void, js_add_character, (const char *name, const char *role, const char *source, const Uint8 *pixels, int width, int height), {
    const image = pixels ? new ImageData(new Uint8ClampedArray(HEAPU8.subarray(pixels, pixels + width * height * 4)), width, height) : null;
    KnightUI.addCharacter(UTF8ToString(name), UTF8ToString(role), UTF8ToString(source), image);
});
EM_JS(int, js_selected_character, (), { return KnightUI.selectedCharacter(); });

// Fill the lobby from the game's roster before pressing Play starts SDL and joins a room.
extern "C" EMSCRIPTEN_KEEPALIVE void knight_load_roster()
{
    for (int id = 0; id < CHARACTER_COUNT; ++id)
    {
        SDL_Surface *sprite = characterSurface(id, SOUTH, "/assets/");
        SDL_Surface *rgba = sprite ? SDL_ConvertSurfaceFormat(sprite, SDL_PIXELFORMAT_RGBA32, 0) : nullptr;
        const auto &entry = CHARACTERS[id];
        js_add_character(entry.name, entry.role, entry.source, rgba ? (Uint8 *)rgba->pixels : nullptr,
                         rgba ? rgba->w : 0, rgba ? rgba->h : 0);
        SDL_FreeSurface(rgba);
        SDL_FreeSurface(sprite);
    }
}

int chooseCharacter(SDL_Renderer *, const CharacterSprites &)
{
    int id = js_selected_character();
    return validCharacter(id) ? id : 0;
}
#else
#include "font.h"

namespace
{
constexpr int columns = 5;
constexpr SDL_Rect play{296, 466, 208, 54};
constexpr SDL_Color ink{233, 237, 242, 255}, muted{172, 185, 198, 255}, gold{245, 197, 24, 255};

SDL_Rect card(int id)
{
    return {21 + (id % columns) * 153, 102 + (id / columns) * 126, 146, 116};
}

void centered(SDL_Renderer *renderer, const std::string &text, int x, int y, int scale, SDL_Color color)
{
    drawText(renderer, text, x - textWidth(text, scale) / 2, y, scale, color);
}

void drawPicker(SDL_Renderer *renderer, const CharacterSprites &sprites, int selected)
{
    SDL_SetRenderDrawColor(renderer, 17, 21, 26, 255);
    SDL_RenderClear(renderer);
    centered(renderer, "CHOOSE YOUR CHARACTER", 400, 42, 4, ink);
    for (int id = 0; id < CHARACTER_COUNT; ++id)
    {
        SDL_Rect box = card(id);
        SDL_SetRenderDrawColor(renderer, 34, 43, 53, 255);
        SDL_RenderFillRect(renderer, &box);
        SDL_Color edge = id == selected ? gold : SDL_Color{67, 80, 94, 255};
        SDL_SetRenderDrawColor(renderer, edge.r, edge.g, edge.b, 255);
        SDL_RenderDrawRect(renderer, &box);
        SDL_Rect portrait{box.x + (box.w - 72) / 2, box.y + 9, 72, 72};
        if (sprites.looks[id][SOUTH])
            SDL_RenderCopy(renderer, sprites.looks[id][SOUTH], nullptr, &portrait);
        const std::string name = CHARACTERS[id].name;
        SDL_Color label = id == selected ? gold : ink;
        size_t space = name.find(' ');
        int x = box.x + box.w / 2;
        if (textWidth(name, 2) > box.w - 16 && space != std::string::npos)
        {
            centered(renderer, name.substr(0, space), x, box.y + 82, 2, label);
            centered(renderer, name.substr(space + 1), x, box.y + 99, 2, label);
        }
        else
            centered(renderer, name, x, box.y + 90, 2, label);
    }
    const auto &entry = CHARACTERS[selected];
    centered(renderer, entry.name, 400, 369, 4, gold);
    centered(renderer, std::string(entry.role) + "  /  " + entry.source, 400, 415, 2, ink);
    SDL_SetRenderDrawColor(renderer, gold.r, gold.g, gold.b, 255);
    SDL_RenderFillRect(renderer, &play);
    centered(renderer, "PLAY", 400, play.y + 16, 3, {30, 23, 0, 255});
    centered(renderer, "ARROW KEYS TO CHOOSE   ENTER TO PLAY", 400, 550, 2, muted);
    SDL_RenderPresent(renderer);
}
}

int chooseCharacter(SDL_Renderer *renderer, const CharacterSprites &sprites)
{
    SDL_RenderSetLogicalSize(renderer, 800, 600);
    int selected = 0;
    bool picked = false;
    while (!picked)
    {
        drawPicker(renderer, sprites, selected);
        SDL_Event event;
        if (!SDL_WaitEvent(&event) || event.type == SDL_QUIT)
            return -1;
        if (event.type == SDL_KEYDOWN)
        {
            switch (event.key.keysym.sym)
            {
            case SDLK_ESCAPE: return -1;
            case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: picked = true; break;
            case SDLK_LEFT:  selected = (selected + CHARACTER_COUNT - 1) % CHARACTER_COUNT; break;
            case SDLK_RIGHT: selected = (selected + 1) % CHARACTER_COUNT; break;
            case SDLK_UP: case SDLK_DOWN: selected = (selected + columns) % CHARACTER_COUNT; break;
            }
        }
        bool click = event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT;
        if (click || event.type == SDL_FINGERDOWN)
        {
            SDL_Point point = click ? SDL_Point{event.button.x, event.button.y}
                                    : SDL_Point{(int)(event.tfinger.x * 800), (int)(event.tfinger.y * 600)};
            picked = SDL_PointInRect(&point, &play);
            for (int id = 0; id < CHARACTER_COUNT; ++id)
            {
                SDL_Rect box = card(id);
                if (SDL_PointInRect(&point, &box))
                    selected = id;
            }
        }
    }
    SDL_RenderSetLogicalSize(renderer, 0, 0);
    return selected;
}
#endif
