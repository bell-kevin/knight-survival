// backup.cpp - Playing over the backup connection: see backup.h.
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#include "backup.h"
#include "characters.h"
#include "text.h"

#include <algorithm>
#include <cmath>

namespace
{
const double WALK_ON_MS = 600;     // walk a knight on for this long after the last word about it
const double MOST_AHEAD_MS = 1500; // without news for longer than this, the copy stands still
const double LATEST_MS = 800;      // a shot flies on for at most this long at once
const size_t MOST_DEEDS = 60;      // in one note
const double SAMPLES_MS = 6000;    // the clock goes by the quickest notes of this long
const float SMOOTHING = 0.10f;     // seconds in which most of a difference is smoothed away
const float TOO_FAR = 140;         // pixels: a bad guy that's this far off just jumps

// Adds a number with one decimal
void addFine(std::string &msg, double value)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), " %.1f", value);
    msg += buf;
}
} // namespace

std::string encodeGuestNote(const GuestNote &note)
{
    std::string msg = "G";
    add(msg, note.epoch);
    add(msg, note.pid);
    add(msg, note.sent);
    add(msg, note.time);
    add(msg, note.level);
    addFine(msg, note.x);
    addFine(msg, note.y);
    add(msg, note.vx);
    add(msg, note.vy);
    add(msg, note.character);
    add(msg, note.deeds.size());
    for (const Deed &d : note.deeds)
    {
        msg += std::string(" ") + d.kind;
        add(msg, d.number);
        add(msg, d.time);
        add(msg, d.level);
        if (d.kind == 'B' || d.kind == 'C')
        {
            add(msg, d.x);
            add(msg, d.y);
        }
        if (d.kind == 'B')
        {
            add(msg, d.vx);
            add(msg, d.vy);
        }
    }
    return msg;
}

bool decodeGuestNote(const std::string &text, GuestNote &out)
{
    if (!text.starts_with("G "))
        return false;
    Reader in{text.c_str() + 1};
    GuestNote n;
    int count = 0;
    if (!in.number(n.epoch) || !in.count(n.pid, 1000000) || !in.number(n.sent) || !in.number(n.time) ||
        !in.count(n.level, 1000000000) || !in.number(n.x) || !in.number(n.y) || !in.number(n.vx) || !in.number(n.vy) ||
        !in.count(n.character, CHARACTER_COUNT - 1) || !in.count(count, (int)MOST_DEEDS))
        return false;
    for (int i = 0; i < count; i++)
    {
        Deed d;
        std::string kind;
        if (!in.word(kind) || kind.size() != 1 || !in.count(d.number, 2000000000) || !in.number(d.time) ||
            !in.count(d.level, 1000000000))
            return false;
        d.kind = kind[0];
        if (d.kind != 'B' && d.kind != 'C' && d.kind != 'F' && d.kind != 'M')
            return false;
        if ((d.kind == 'B' || d.kind == 'C') && (!in.number(d.x) || !in.number(d.y)))
            return false;
        if (d.kind == 'B' && (!in.number(d.vx) || !in.number(d.vy)))
            return false;
        n.deeds.push_back(d);
    }
    if (!in.end())
        return false;
    out = std::move(n);
    return true;
}

std::string encodeHostNote(const HostNote &note)
{
    std::string msg = "N";
    add(msg, note.time);
    add(msg, note.guests.size());
    for (const GuestLine &g : note.guests)
    {
        msg += " " + g.peer;
        add(msg, g.pid);
        add(msg, g.seen);
        add(msg, g.sent);
        add(msg, g.held);
    }
    for (size_t i = 0; i < note.world.players.size(); i++)
    {
        add(msg, i < note.speeds.size() ? note.speeds[i].x : 0);
        add(msg, i < note.speeds.size() ? note.speeds[i].y : 0);
    }
    for (const EnemyState &e : note.world.enemies)
        add(msg, e.id);
    return msg + " " + encodeSnapshot(note.world);
}

bool decodeHostNote(const std::string &text, HostNote &out)
{
    size_t at = text.find(" W ");
    HostNote n;
    if (!text.starts_with("N ") || at == std::string::npos || !decodeSnapshot(text.substr(at + 1), n.world))
        return false;
    std::string head = text.substr(1, at - 1);
    Reader in{head.c_str()};
    int count = 0;
    if (!in.number(n.time) || !in.count(count, 64))
        return false;
    for (int i = 0; i < count; i++)
    {
        GuestLine g;
        if (!in.word(g.peer) || !in.count(g.pid, 1000000) || !in.count(g.seen, 2000000000) || !in.number(g.sent) || !in.number(g.held))
            return false;
        n.guests.push_back(g);
    }
    for (size_t i = 0; i < n.world.players.size(); i++)
    {
        Point v;
        if (!in.number(v.x) || !in.number(v.y))
            return false;
        n.speeds.push_back(v);
    }
    for (EnemyState &e : n.world.enemies)
    {
        if (!in.count(e.id, 2000000000))
            return false;
    }
    if (!in.end())
        return false;
    out = std::move(n);
    return true;
}

// The quickest of the last notes tell the most: whatever was slower waited somewhere on the way.
// How long the quickest took is half of the quickest round trip.
void HostClock::heard(double now, double hostTime, double sent, double held)
{
    samples.push_back({now, now - hostTime, sent > 0 ? std::max(0.0, now - sent - held) : -1});
    while (now - samples.front().now > SAMPLES_MS)
        samples.pop_front();
    double gap = samples.front().gap, quickest = -1;
    for (const Sample &s : samples)
    {
        gap = std::min(gap, s.gap);
        if (s.trip >= 0 && (quickest < 0 || s.trip < quickest))
            quickest = s.trip;
    }
    trip = quickest < 0 ? 300 : quickest;
    double target = gap - trip / 2;
    // Ease into small corrections, so that nothing on the screen jumps because of them.
    offset = !set || std::fabs(target - offset) > 400 ? target : offset + (target - offset) * 0.25;
    set = true;
}

void Walk::to(float x, float y, double now)
{
    if (now - markedAt < window)
        return;
    float seconds = (float)(now - markedAt) / 1000, dx = x - mark.x, dy = y - mark.y, most = PLAYER_SPEED * 1.2f;
    bool jumped = x < 0 || mark.x < 0 || seconds > 1 || std::hypot(dx, dy) > most * seconds + 8; // out, back in, or on another level
    v = jumped ? Point{0, 0} : Point{std::clamp(dx / seconds, -most, most), std::clamp(dy / seconds, -most, most)};
    mark = {x, y};
    markedAt = now;
}

bool FarGuest::heard(const GuestNote &note, double now)
{
    if (note.sent <= sent)
        return false;
    sent = note.sent;
    heardAt = now;
    return true;
}

void FarGuest::arrived(World &world, int pid, const GuestNote &note, double now)
{
    // How long ago was that? Trust the guest's idea of our clock, within reason.
    double age = std::clamp(now - note.time, 0.0, WALK_ON_MS);
    if (heard(note, now))
    {
        speed = {0, 0};
        if (note.x < 0)
        {
            world.setPlayerPosition(pid, DEAD, DEAD);
        }
        else if (note.level == world.number())
        {
            float most = PLAYER_SPEED * 1.2f;
            speed = {std::clamp(note.vx, -most, most), std::clamp(note.vy, -most, most)};
            walksUntil = now - age + WALK_ON_MS;
            world.setPlayerPosition(pid, note.x, note.y);
            world.walkPlayer(pid, speed.x * (float)age / 1000, speed.y * (float)age / 1000);
        }
        world.setCharacter(pid, note.character);
    }
    for (const Deed &d : note.deeds)
    {
        if (d.number <= seen)
            continue;
        seen = d.number;
        if (d.level != world.number())
            continue; // the team has moved on since
        if (d.kind == 'B')
            world.addBullet(d.x, d.y, d.vx, d.vy, (float)std::clamp(now - d.time, 0.0, LATEST_MS) / 1000);
        else if (d.kind == 'C')
            world.claimCoin(pid, d.x, d.y);
        else if (d.kind == 'F')
            world.requestFinalLevel(pid);
        else
            world.requestHalfwayLevel(pid);
    }
}

void FarGuest::walkOn(World &world, int pid, float dt, double now)
{
    if (now < walksUntil)
        world.walkPlayer(pid, speed.x * dt, speed.y * dt);
}

GuestLine FarGuest::line(const std::string &peer, int pid, double now) const
{
    return {peer, pid, seen, sent, sent > 0 ? now - heardAt : 0};
}

void Guess::arrived(const HostNote &note, const GuestLine *line, double now)
{
    clock.heard(now, note.time, line ? line->sent : 0, line ? line->held : 0);
    if (copy && note.world.epoch == last.world.epoch && note.time <= last.time)
        return; // it was overtaken on the way
    last = note;
    if (line)
    {
        myPid = line->pid;
        std::erase_if(deeds, [&](const Deed &d) { return d.number <= line->seen; });
    }
    fresh = true;
}

void Guess::shoot(float x, float y, float vx, float vy, double now)
{
    if (deeds.size() >= MOST_DEEDS)
        return; // nothing gets through, or somebody has a very quick finger
    deeds.push_back({++lastDeed, 'B', clock.at(now), last.world.level, x, y, vx, vy});
    if (copy && !fresh)
        copy->addBullet(x, y, vx, vy);
}

void Guess::enterCode(char kind, double now)
{
    deeds.push_back({++lastDeed, kind, clock.at(now), last.world.level});
}

void Guess::doAgain(const Deed &deed, float late)
{
    if (deed.level != last.world.level)
        return;
    if (deed.kind == 'B')
        copy->addBullet(deed.x, deed.y, deed.vx, deed.vy, late);
    else if (deed.kind == 'C')
        copy->claimCoin(myPid, deed.x, deed.y);
}

void Guess::playOn(float x, float y, double until)
{
    const double tick = TICK * 1000;
    until = std::min(until, last.time + MOST_AHEAD_MS);
    while (played + tick <= until)
    {
        copy->setPlayerPosition(myPid, x, y);
        for (size_t i = 0; i < last.world.players.size() && played - last.time < WALK_ON_MS; i++)
        {
            if (int id = last.world.players[i].id; id != myPid)
                copy->walkPlayer(id, last.speeds[i].x * TICK, last.speeds[i].y * TICK);
        }
        copy->step(TICK);
        played += tick;
        for (Point coin : copy->takenCoins())
            deeds.push_back({++lastDeed, 'C', played, last.world.level, coin.x, coin.y});
        if (fresh) // catching up: shots we fired after the note was written fly from when we fired them
        {
            for (const Deed &d : deeds)
            {
                if (d.kind == 'B' && d.time > played - tick && d.time <= played)
                    doAgain(d, (float)(played - d.time) / 1000);
            }
        }
    }
}

void Guess::update(float x, float y, float dt, double now)
{
    double until = clock.at(now);
    std::map<int, Point> shown;
    if (fresh)
    {
        for (const EnemyState &e : view.enemies)
            shown[e.id] = {e.x, e.y};
        bool sameLevel = copy && view.epoch == last.world.epoch && view.level == last.world.level;
        copy.emplace(last.world.epoch, 1u);
        copy->seed(last.world);
        copy->guessFor(myPid);
        played = last.time;
        copy->setPlayerPosition(myPid, x, y);
        for (const Deed &d : std::vector<Deed>(deeds))
        {
            if (d.kind == 'C' || d.time <= last.time)
                doAgain(d, (float)std::clamp(last.time - d.time, 0.0, LATEST_MS) / 1000);
        }
        if (!sameLevel)
        {
            shown.clear();
            offsets.clear();
        }
    }
    if (!copy)
        return;
    playOn(x, y, until);
    if (fresh)
        // Shots from the last moment, which the copy's clock hasn't reached yet
        for (const Deed &d : std::vector<Deed>(deeds))
        {
            if (d.kind == 'B' && d.time > std::max(played, last.time))
                doAgain(d, 0);
        }

    view = unsmoothed();
    float keep = std::exp(-dt / SMOOTHING);
    for (EnemyState &e : view.enemies)
    {
        if (auto was = shown.find(e.id); was != shown.end())
            offsets[e.id] = {was->second.x - e.x, was->second.y - e.y};
        auto offset = offsets.find(e.id);
        if (offset == offsets.end())
            continue;
        Point &o = offset->second;
        o = {o.x * keep, o.y * keep};
        if (std::hypot(o.x, o.y) > TOO_FAR || std::hypot(o.x, o.y) < 0.5f)
        {
            offsets.erase(offset);
            continue;
        }
        e.x += o.x;
        e.y += o.y;
    }
    fresh = false;
}

Snapshot Guess::unsmoothed() const
{
    if (!copy)
        return last.world;
    Snapshot s = copy->snapshot(last.world.hostId);
    s.generation = last.world.generation;
    return s;
}

GuestNote Guess::note(float x, float y, Point speed, int character, double now) const
{
    GuestNote n;
    n.epoch = last.world.epoch;
    n.pid = myPid;
    n.sent = now;
    n.time = clock.at(now);
    n.level = last.world.level;
    n.x = x;
    n.y = y;
    n.vx = speed.x;
    n.vy = speed.y;
    n.character = character;
    n.deeds.assign(deeds.begin(), deeds.begin() + (std::ptrdiff_t)std::min(deeds.size(), MOST_DEEDS));
    return n;
}
