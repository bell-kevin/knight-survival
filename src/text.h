// text.h - Writing and reading the numbers in the game's messages.
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

// Adds a number to a message, rounded to a whole pixel (like the original server)
inline void add(std::string &msg, double value)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), " %.0f", value);
    msg += buf;
}

// Reads numbers one after another from a line, rejecting anything that isn't a sane number.
struct Reader
{
    const char *p;

    bool end()
    {
        while (std::isspace((unsigned char)*p))
            ++p;
        return *p == '\0';
    }

    bool number(double &out)
    {
        char *end = nullptr;
        out = std::strtod(p, &end);
        if (end == p || !std::isfinite(out) || std::fabs(out) > 1e15)
            return false;
        p = end;
        return true;
    }
    bool number(float &out)
    {
        double d;
        if (!number(d) || std::fabs(d) > 1e6)
            return false;
        out = (float)d;
        return true;
    }
    bool count(int &out, int max)
    {
        double d;
        if (!number(d) || d < 0 || d > max || d != std::floor(d))
            return false;
        out = (int)d;
        return true;
    }
    bool word(std::string &out)
    {
        if (end())
            return false;
        out.clear();
        while (*p && !std::isspace((unsigned char)*p))
            out += *p++;
        return true;
    }
};
