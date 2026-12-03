// Playable characters. Their roster positions also identify them in world snapshots.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <iterator>

struct Character
{
    const char *name;
    const char *role;
    const char *source;
};

inline constexpr Character CHARACTERS[] = {
    {"White Knight", "Castle guard", "Knight Survival"},
    {"Tux", "Penguin adventurer", "SuperTux"},
    {"Konrad", "Rebel commander", "The Battle for Wesnoth"},
    {"Dorothy Gale", "Kansas farm girl", "The Wonderful Wizard of Oz"},
    {"Captain Nemo", "Submarine captain", "Twenty Thousand Leagues Under the Seas"},
    {"Sherlock Holmes", "Consulting detective", "The Adventures of Sherlock Holmes"},
    {"Robot Maria", "Mechanical double", "Metropolis"},
    {"Count Orlok", "Vampire", "Nosferatu"},
    {"Bea Bell", "Beekeeper", "Knight Survival"},
    {"Rosa Vale", "Firefighter", "Knight Survival"},
};

inline constexpr int CHARACTER_COUNT = static_cast<int>(std::size(CHARACTERS));
inline constexpr bool validCharacter(int id) { return id >= 0 && id < CHARACTER_COUNT; }
