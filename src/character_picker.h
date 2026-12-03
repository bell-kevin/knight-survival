// The same eight views are used in the field and in the character picker.
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL2/SDL.h>
#include <array>
#include <string>

#include "characters.h"

inline constexpr const char *DIRECTIONS[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
inline constexpr int SOUTH = 4;

struct CharacterSprites
{
    std::array<std::array<SDL_Texture *, 8>, CHARACTER_COUNT> looks{};
    void load(SDL_Renderer *renderer, const std::string &assets);
    void destroy();
};

// The browser has a lobby. The native game shows its picker before connecting to a world.
// Returns the character id, or -1 when the player closes the window.
int chooseCharacter(SDL_Renderer *renderer, const CharacterSprites &sprites);
