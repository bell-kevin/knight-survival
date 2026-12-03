// Hand-drawn roster sprites. Direction runs clockwise from north, as in main.cpp.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL2/SDL.h>

// Character 0 uses the original knight's BMP files. The caller frees the RGBA surface.
SDL_Surface *makeCharacterSurface(int character, int face);
