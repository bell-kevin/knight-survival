// backup_test.cpp - Plays whole games over a make-believe backup connection, where notes are late,
// overtaken or lost, and checks that the guests see the game the host is running (src/backup.h).
// Run with: ctest --test-dir build   (or just ./build/backup-test [-v])
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <queue>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "backup.h"

static int failures = 0;
static bool talkative = false;

#define CHECK(condition)                                                     \
    do                                                                       \
    {                                                                        \
        if (!(condition))                                                    \
        {                                                                    \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition);       \
            failures++;                                                      \
        }                                                                    \
    } while (0)

static void notesSurviveTheTrip()
{
    GuestNote g;
    g.epoch = 1.7e12;
    g.pid = 3;
    g.sent = 123456;
    g.time = 654321;
    g.level = 4;
    g.x = 100.5f;
    g.y = 200.5f;
    g.vx = -250;
    g.character = 9;
    g.deeds = {{7, 'B', 654300, 4, 1, 2, 600, 0}, {8, 'C', 654310, 4, 30, 40}, {9, 'M', 654311, 4}};
    GuestNote back;
    CHECK(decodeGuestNote(encodeGuestNote(g), back) && encodeGuestNote(back) == encodeGuestNote(g));
    CHECK(back.deeds.size() == 3 && back.deeds[0].vx == 600 && back.deeds[1].y == 40 && back.deeds[2].kind == 'M');
    CHECK(back.x == 100.5f && back.vx == -250 && back.character == 9);

    World world(1.7e12, 1);
    int one = world.addPlayer(), two = world.addPlayer();
    world.setPlayerPosition(one, 100, 300);
    world.setPlayerPosition(two, 140, 300);
    world.requestFinalLevel(one); // where there are bad guys from the start
    HostNote h;
    h.time = 654321;
    h.world = world.snapshot(one);
    h.speeds = {{250, 0}, {0, -177}};
    h.guests = {{"abcdef", 2, 9, 123456, 17}, {"ghijkl", 0, 0, 0, 0}};
    HostNote there;
    std::string text = encodeHostNote(h);
    CHECK(h.world.enemies.size() > 1);
    CHECK(decodeHostNote(text, there) && encodeHostNote(there) == text);
    CHECK(there.guests.size() == 2 && there.guests[0].peer == "abcdef" && there.guests[0].seen == 9);
    CHECK(there.speeds.size() == 2 && there.speeds[1].y == -177);
    CHECK(there.world.enemies.size() == h.world.enemies.size() && there.world.enemies.back().id == h.world.enemies.back().id);

    // Anything cut short or made up is turned down, and leaves the last good note alone
    std::string note = encodeGuestNote(g);
    for (size_t n = 0; n < note.size() - 1; n++)
        CHECK(note[n] == ' ' || !decodeGuestNote(note.substr(0, n), back) || encodeGuestNote(back) != note);
    for (const char *bad : {"", "G", "G 1", "N 1 0", "G 1 2 3 4 5 6 7 8 9 99 0", "G 1 2 3 4 5 6 7 8 9 0 1 Z 1 2 3", "G 1 2 3 4 5 6 7 8 9 0 9999"})
        CHECK(!decodeGuestNote(bad, back));
    for (const char *bad : {"", "N", "N 1 0", "W 1 0 0 0 1 0 0 0 0 0 0", "N 1 1 abc W 1 0 0 0 1 0 0 0 0 0 0", "N 1 0 5 W 1 0 0 0 1 0 0 0 0 0 0"})
        CHECK(!decodeHostNote(bad, there));
    CHECK(there.guests.size() == 2);
}

// ---------------------------------------------------------------------------------------------
// Whole games
// ---------------------------------------------------------------------------------------------

struct Line // one way between two players
{
    double delay = 80, jitter = 40, lost = 0; // ms, ms, and which part of the notes
};

struct Note
{
    double at;
    int to; // 0: the host
    int from;
    std::string text;
    bool operator<(const Note &o) const { return at > o.at; }
};

// Somebody who plays by what their screen shows: collects coins, shoots, and runs into trouble
struct Bot
{
    float x = DEAD, y = DEAD, health = 100, safe = 0, dead = 0, cool = 0;
    int level = 0;
    double epoch = 0;
    int shots = 0, hurts = 0;

    template <class Shoot> void play(const Snapshot &s, float dt, std::mt19937 &rng, Shoot shoot)
    {
        const Level &map = builtInLevel(s.map);
        if (s.level != level || s.epoch != epoch)
        {
            level = s.level;
            epoch = s.epoch;
            appear(map, rng);
        }
        if (x < 0)
        {
            if ((dead += dt) > 1)
                appear(map, rng);
            return;
        }
        safe -= dt;
        cool -= dt;

        // Walk to the nearest coin, or to the door once it's open
        std::vector<int> goals;
        if (s.coinsLeft == 0 && !map.doors.empty())
            goals.push_back(map.spotNear(map.doors[0].area.x + 12, map.doors[0].area.y + 12));
        else
            for (const Point &c : s.coins)
                goals.push_back(map.spotNear(c.x - 12, c.y - 12));
        std::vector<int> distance = map.distances(goals);
        int here = map.spotNear(x, y);
        if (here >= 0 && distance[(size_t)here] >= 0)
        {
            Point goal = map.spotPosition(map.downhill(here, distance));
            if (distance[(size_t)here] == 0)
                for (const Point &c : s.coins)
                    if (std::hypot(c.x - 12 - x, c.y - 12 - y) < 40)
                        goal = {c.x - 12, c.y - 12};
            float dx = goal.x - x, dy = goal.y - y, d = std::hypot(dx, dy), step = std::min(d, PLAYER_SPEED * dt);
            Rect me{x, y, PLAYER_SIZE, PLAYER_SIZE};
            if (d > 0.5f)
                map.slide(me, dx / d * step, dy / d * step);
            x = me.x;
            y = me.y;
        }

        const EnemyState *nearest = nullptr;
        float best = 1e9f;
        for (const EnemyState &e : s.enemies)
        {
            float size = enemyType(e.kind).size, d = std::hypot(e.x + size / 2 - x - 20, e.y + size / 2 - y - 20);
            if (d < best)
            {
                best = d;
                nearest = &e;
            }
            if (safe <= 0 && checkCollision({x, y, PLAYER_SIZE, PLAYER_SIZE}, {e.x, e.y, size, size}))
            {
                health -= (float)enemyType(e.kind).damage;
                hurts++;
                safe = 1;
            }
        }
        if (health <= 0)
        {
            x = y = DEAD;
            dead = 0;
            return;
        }
        if (nearest && best < 350 && cool <= 0)
        {
            float half = enemyType(nearest->kind).size / 2, dx = nearest->x + half - x - 20, dy = nearest->y + half - y - 20;
            float d = std::max(1.0f, std::hypot(dx, dy));
            shoot(x + 20, y + 20, dx / d * BULLET_SPEED, dy / d * BULLET_SPEED);
            shots++;
            cool = 0.25f;
        }
    }

    void appear(const Level &map, std::mt19937 &rng)
    {
        const Point &p = map.playerSpawns[rng() % map.playerSpawns.size()];
        x = p.x - 20;
        y = p.y - 20;
        health = 100;
        safe = 2;
    }
};

struct Result
{
    int score = 0, level = 0, shots = 0, hurts = 0;
    int beaten = 0, back = 0;  // bad guys gone from a guest's screen, and the ones that came back
    int coins = 0, wrongCoins = 0; // coins gone from a guest's screen that the host still has later
    double off = 0, offMost = 0;   // how far bad guys are from where the host has them: usually, and 95% of the time
    double jump = 0;               // the same for how far one moves on the screen in a frame, 99.9% of the time
    double rate = 0, size = 0;     // notes a second from everybody together, and their usual length
    int resets = 0;
};

static Result play(int guests, const Line &line, float seconds, unsigned seed, int startLevel = 1)
{
    std::mt19937 rng(seed);
    auto chance = [&] { return std::uniform_real_distribution<double>(0, 1)(rng); };
    std::priority_queue<Note> air;
    World world(1.7e12, seed);
    int hostId = world.addPlayer();
    if (startLevel > 1)
    {
        Snapshot s = world.snapshot(hostId);
        s.level = startLevel;
        s.map = (startLevel - 1) % (int)builtInLevels().levels.size();
        s.coinsLeft = builtInLevel(s.map).coins;
        s.coins.clear();
        world.seed(s);
    }

    struct Player
    {
        Bot bot;
        Guess guess;
        Walk walk{50};
        double ahead; // its clock runs this much ahead of the host's
        std::map<int, double> gone;
        std::map<std::pair<int, int>, double> took;
        std::map<int, Point> was;
        int wasLevel = 0;
    };
    std::vector<std::unique_ptr<Player>> players;
    std::map<int, FarGuest> far;
    std::map<int, int> pids;
    std::map<int, Walk> walks;
    for (int i = 1; i <= guests; i++)
    {
        players.push_back(std::make_unique<Player>());
        players.back()->ahead = 1e6 * chance();
        pids[i] = world.addPlayer();
    }

    Bot host;
    Result result;
    std::vector<double> offs, jumps;
    double notes = 0, letters = 0;
    int lastScore = 0;
    auto post = [&](int from, int to, const std::string &text, double now) {
        if (chance() >= line.lost)
            air.push({now + line.delay - line.jitter * std::log(1 - chance() * 0.999), to, from, text});
    };

    for (int frame = 0; frame < (int)(seconds * 60); frame++)
    {
        double now = 1000 + frame * 1000.0 / 60;
        for (; !air.empty() && air.top().at <= now; air.pop())
        {
            const Note &n = air.top();
            if (n.to == 0)
            {
                GuestNote g;
                CHECK(decodeGuestNote(n.text, g));
                far[n.from].arrived(world, pids[n.from], g, now);
                continue;
            }
            HostNote h;
            CHECK(decodeHostNote(n.text, h));
            Player &p = *players[(size_t)n.to - 1];
            const GuestLine *mine = nullptr;
            for (const GuestLine &l : h.guests)
                if (l.peer == "g" + std::to_string(n.to))
                    mine = &l;
            p.guess.arrived(h, mine, now + p.ahead);
        }

        // The host: its own knight, then a step of the world
        host.play(world.snapshot(hostId), TICK, rng, [&](float x, float y, float vx, float vy) { world.addBullet(x, y, vx, vy); });
        world.setPlayerPosition(hostId, host.x, host.y);
        for (auto &[i, guest] : far)
            guest.walkOn(world, pids[i], TICK, now);
        world.step(TICK);
        Snapshot truth = world.snapshot(hostId);
        result.resets += truth.score < lastScore;
        lastScore = truth.score;
        for (const PlayerState &p : truth.players)
            walks[p.id].to(p.x, p.y, now);
        if (frame % 20 == 0)
        {
            HostNote h;
            h.time = now;
            h.world = truth;
            for (const PlayerState &p : truth.players)
                h.speeds.push_back(walks[p.id].speed());
            for (int i = 1; i <= guests; i++)
                h.guests.push_back(far[i].line("g" + std::to_string(i), pids[i], now));
            std::string text = encodeHostNote(h);
            notes++;
            letters += (double)text.size();
            for (int i = 1; i <= guests; i++)
                post(0, i, text, now);
        }

        for (int i = 1; i <= guests; i++)
        {
            Player &p = *players[(size_t)i - 1];
            double mine = now + p.ahead;
            const Snapshot &seen = p.guess.world();
            if (seen.epoch > 0)
                p.bot.play(seen, TICK, rng, [&](float x, float y, float vx, float vy) { p.guess.shoot(x, y, vx, vy, mine); });
            p.walk.to(p.bot.x, p.bot.y, mine);
            std::set<int> before;
            std::set<std::pair<int, int>> coinsBefore;
            for (const EnemyState &e : seen.enemies)
                before.insert(e.id);
            for (const Point &c : seen.coins)
                coinsBefore.insert({(int)c.x, (int)c.y});
            int levelBefore = seen.level;
            p.guess.update(p.bot.x, p.bot.y, TICK, mine);
            if (seen.epoch > 0 && (frame + i * 4) % 20 == 0)
            {
                std::string text = encodeGuestNote(p.guess.note(p.bot.x, p.bot.y, p.walk.speed(), i, mine));
                notes++;
                letters += (double)text.size();
                post(i, 0, text, now);
            }

            // What does this guest see, against how it really is?
            if (seen.level != truth.level || seen.epoch != truth.epoch || seen.level != levelBefore)
            {
                p.gone.clear();
                p.took.clear();
                p.was.clear();
                continue;
            }
            std::map<int, Point> is, there;
            std::set<std::pair<int, int>> coins, realCoins;
            for (const EnemyState &e : seen.enemies)
                is[e.id] = {e.x, e.y};
            for (const EnemyState &e : truth.enemies)
                there[e.id] = {e.x, e.y};
            for (const Point &c : seen.coins)
                coins.insert({(int)c.x, (int)c.y});
            for (const Point &c : truth.coins)
                realCoins.insert({(int)c.x, (int)c.y});
            for (auto &[id, at] : is)
            {
                if (there.count(id))
                    offs.push_back(std::hypot(at.x - there[id].x, at.y - there[id].y));
                if (p.was.count(id))
                    jumps.push_back(std::hypot(at.x - p.was[id].x, at.y - p.was[id].y));
            }
            p.was = is;
            for (int id : before)
                if (!is.count(id))
                    p.gone[id] = now;
            for (auto &c : coinsBefore)
                if (!coins.count(c))
                    p.took[c] = now;
            for (auto it = p.gone.begin(); it != p.gone.end();)
            {
                if (now - it->second < 1500)
                {
                    ++it;
                    continue;
                }
                result.beaten++;
                result.back += (int)there.count(it->first);
                it = p.gone.erase(it);
            }
            for (auto it = p.took.begin(); it != p.took.end();)
            {
                if (now - it->second < 1500)
                {
                    ++it;
                    continue;
                }
                result.coins++;
                result.wrongCoins += (int)realCoins.count(it->first);
                it = p.took.erase(it);
            }
        }
    }
    auto part = [](std::vector<double> &list, double share) {
        if (list.empty())
            return 0.0;
        std::sort(list.begin(), list.end());
        return list[std::min(list.size() - 1, (size_t)((double)list.size() * share))];
    };
    result.off = part(offs, 0.5);
    result.offMost = part(offs, 0.95);
    result.jump = part(jumps, 0.999);
    result.score = world.snapshot(hostId).score;
    result.level = world.number();
    for (auto &p : players)
    {
        result.shots += p->bot.shots;
        result.hurts += p->bot.hurts;
    }
    result.rate = notes / seconds;
    result.size = letters / notes;
    return result;
}

static Result tell(const char *what, const Result &r)
{
    if (talkative)
        std::printf("%-34s level %d score %d resets %d | shots %d hurts %d | bad guys gone %d, back %d | coins %d, wrong %d | off by %.1f px, 95%% %.1f, "
                    "jump %.1f | %.1f notes/s of %.0f\n",
                    what, r.level, r.score, r.resets, r.shots, r.hurts, r.beaten, r.back, r.coins, r.wrongCoins, r.off, r.offMost, r.jump, r.rate, r.size);
    return r;
}

static void guestsSeeTheHostsGame()
{
    for (unsigned seed = 1; seed <= 3; seed++)
    {
        Result r = tell("two players, good line", play(1, {60, 20, 0}, 90, seed));
        CHECK(r.off < 6 && r.offMost < 30);
        CHECK(r.beaten >= 5 && r.back * 10 <= r.beaten);
        CHECK(r.coins >= 5 && r.wrongCoins * 20 <= r.coins);
    }
    for (unsigned seed = 1; seed <= 3; seed++)
    {
        Result r = tell("two players, usual line", play(1, {100, 60, 0.02}, 90, seed));
        CHECK(r.beaten >= 5 && r.back * 10 <= r.beaten);
        CHECK(r.coins >= 5 && r.wrongCoins * 10 <= r.coins);
    }
    for (unsigned seed = 1; seed <= 3; seed++)
        tell("two players, poor line", play(1, {200, 150, 0.1}, 90, seed));
    for (unsigned seed = 1; seed <= 2; seed++)
        tell("four players, usual line", play(3, {100, 60, 0.02}, 90, seed));
    tell("eight players, usual line", play(7, {100, 60, 0.02}, 90, 1));
    for (int level : {5, 8, 12, 15})
        tell(("two players, level " + std::to_string(level)).c_str(), play(1, {100, 60, 0.02}, 90, 1, level));
}

// However much a guest does while nothing gets through, its next note can still be read
static void aLongSilenceIsNoTrouble()
{
    World world(1.7e12, 1);
    int host = world.addPlayer(), guest = world.addPlayer();
    world.setPlayerPosition(host, 100, 300);
    world.setPlayerPosition(guest, 300, 300);
    HostNote h;
    h.time = 1000;
    h.world = world.snapshot(host);
    h.speeds.resize(2);
    h.guests = {{"guest", guest, 0, 0, 0}};
    Guess guess(guest);
    guess.arrived(h, &h.guests[0], 5000);
    for (int i = 0; i < 600; i++)
    {
        double now = 5000 + i * 1000.0 / 60;
        for (int n = 0; n < 5; n++)
            guess.shoot(300, 300, 600, 0, now);
        Point at = guess.world().coins.empty() ? Point{300, 300} : guess.world().coins[0]; // jumps from coin to coin
        guess.update(at.x, at.y, TICK, now);
    }
    GuestNote note, read = guess.note(300, 300, {0, 0}, 0, 15000);
    CHECK(read.deeds.size() == 60 && decodeGuestNote(encodeGuestNote(read), note) && note.deeds.size() == 60);
    CHECK(guess.ahead() <= 1500 && guess.busy());
    FarGuest far;
    far.arrived(world, guest, note, 11000);
    CHECK(far.line("guest", guest, 11000).seen == note.deeds.back().number);
}

int main(int argc, char *argv[])
{
    talkative = argc > 1 && std::strcmp(argv[1], "-v") == 0;
    notesSurviveTheTrip();
    aLongSilenceIsNoTrouble();
    guestsSeeTheHostsGame();
    if (failures == 0)
        std::printf("All backup tests passed\n");
    return failures == 0 ? 0 : 1;
}
