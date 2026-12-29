// backup.h - Playing over the backup connection.
//
// When two players' networks won't let their browsers connect directly, which is common on mobile
// data, their messages go through public Nostr relays instead (see web/backup.js). Those are meant
// for short notes, not for a world 30 times a second, so over the backup everybody sends about 4
// notes a second, and both sides fill in what happens between them:
//
//   * The guest plays on in a copy of the host's world (Guess). It runs the same rules, a moment
//     ahead of the last note, to where the host's world must be by now. So bad guys keep walking,
//     and the guest's own shots and coins count at once on its screen. The next note from the host
//     sets the copy right, and small differences are smoothed away.
//   * The host walks the guest's knight on in the direction it was going (FarGuest), and lets a
//     shot that arrives late fly the distance it has already flown.
//
// Any note can get lost, come twice or come late. Every note says everything that still matters:
// the host's has the whole world, and the guest's repeats what it did (its deeds: shots, coins and
// codes) until the host says it has seen them.
//
// Nothing here touches the network or the screen, so tests/world_test.cpp can play whole games
// with notes that are late or lost.
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "world.h"

// Times are in milliseconds on the clock of whoever is hosting, unless they say otherwise.

struct Deed
{
    int number = 0; // 1, 2, 3...: the host sees each one once
    char kind = 0;  // 'B' a shot, 'C' a coin, 'F' and 'M' the level-one codes
    double time = 0;
    int level = 0;  // the level it happened on
    float x = 0, y = 0, vx = 0, vy = 0;
};

struct GuestNote
{
    double epoch = 0; // the world it's about
    int pid = 0;      // the guest's player id there (0: it doesn't have one yet)
    double sent = 0;  // when, on the guest's own clock
    double time = 0;  // the same moment on the host's clock, as far as the guest knows
    int level = 0;
    float x = DEAD, y = DEAD, vx = 0, vy = 0; // its knight, and which way that is walking
    int character = 0;
    std::vector<Deed> deeds; // all the host hasn't seen yet
};

// What the host's note says to one guest
struct GuestLine
{
    std::string peer;
    int pid = 0;      // its player id (0: no room, it can only watch)
    int seen = 0;     // the number of its last deed that's in this world
    double sent = 0;  // the `sent` of its last note...
    double held = 0;  // ...and how long ago that arrived
};

struct HostNote
{
    double time = 0;
    std::vector<GuestLine> guests;
    std::vector<Point> speeds; // which way each of world.players is walking
    Snapshot world;            // with the ids of its bad guys
};

// "G <epoch> <pid> ...", and "N <time> ... W ..." with the world as encodeSnapshot() writes it.
// Reading returns false (and leaves `out` alone) on bad input.
std::string encodeGuestNote(const GuestNote &note);
bool decodeGuestNote(const std::string &text, GuestNote &out);
std::string encodeHostNote(const HostNote &note);
bool decodeHostNote(const std::string &text, HostNote &out);

// Works out what the host's clock says, from the notes' travel times.
class HostClock
{
public:
    // A note written at `hostTime` arrived `now`. `sent`: our note it answers was sent then (0: none yet).
    void heard(double now, double hostTime, double sent, double held);
    double at(double now) const { return now - offset; }
    double roundTrip() const { return trip; } // ms there and back, for a quick note

private:
    struct Sample
    {
        double now, gap, trip;
    };
    std::deque<Sample> samples;
    double offset = 0, trip = 0;
    bool set = false;
};

// Which way a knight is walking, worked out from where it is
class Walk
{
public:
    explicit Walk(double windowMs = 80) : window(windowMs) {}
    void to(float x, float y, double now); // call every frame
    Point speed() const { return v; }

private:
    double window, markedAt = 0;
    Point mark{DEAD, DEAD}, v{0, 0};
};

// The host's side of one guest on the backup.
class FarGuest
{
public:
    void arrived(World &world, int pid, const GuestNote &note, double now);
    bool heard(const GuestNote &note, double now); // false: it was overtaken on the way
    void walkOn(World &world, int pid, float dt, double now); // call before every step of the world
    GuestLine line(const std::string &peer, int pid, double now) const;

private:
    int seen = 0;
    double sent = 0, heardAt = 0;
    Point speed{0, 0};
    double walksUntil = 0;
};

// The guest's side: its copy of the host's world.
class Guess
{
public:
    // `pid`: our player id in this world, if we already have one (from its last host)
    explicit Guess(int pid = 0) : myPid(pid) {}

    // The host's note arrived. `line` is what it says to us, if anything.
    void arrived(const HostNote &note, const GuestLine *line, double now);
    void shoot(float x, float y, float vx, float vy, double now);
    void enterCode(char kind, double now); // 'F' or 'M'
    // Plays on up to `now`, with our knight here.
    void update(float x, float y, float dt, double now);

    const Snapshot &world() const { return view; }
    Snapshot unsmoothed() const; // the same moment, but exactly as the copy has it
    GuestNote note(float x, float y, Point speed, int character, double now) const;
    bool busy() const { return !deeds.empty(); } // is there anything the host hasn't seen yet?
    double ahead() const { return played - last.time; } // how far we're past the last note, in ms
    double roundTrip() const { return clock.roundTrip(); }

private:
    void playOn(float x, float y, double until);
    void doAgain(const Deed &deed, float late);

    HostClock clock;
    HostNote last;
    std::optional<World> copy;
    double played = 0;    // the time the copy has reached
    bool fresh = false;   // a note has arrived since the last update
    int myPid;
    int lastDeed = 0;
    std::vector<Deed> deeds; // that the host hasn't seen yet
    std::map<int, Point> offsets; // bad guy id -> how far from the copy it's still shown
    Snapshot view;
};
