// world.h - The shared game world: the rules that used to live in server/server.cpp.
//
// The same code runs in three places:
//   * the native dedicated server (server/server.cpp),
//   * a native client that found no server and plays solo,
//   * the browser of whichever player is currently hosting an online room.
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <random>
#include <string>
#include <utility>
#include <vector>

#include "level.h" // the field, its walls and doors, and the kinds of bad guys

const float PLAYER_SIZE = KNIGHT_SIZE;
const float PLAYER_SPEED = 250.0f; // pixels per second
const float HURT_TIME = 0.15f;     // seconds a bad guy flashes after a bullet hits it
const float COIN_SIZE = 15.0f;
const float BULLET_SIZE = 8.0f;
const float BULLET_SPEED = 600.0f;
const int COIN_COUNT = 5;
const int POINTS_PER_ENEMY = 5; // every 5 points brings another enemy
const int MAX_PLAYERS = 8; // README.md and web/shell.html tell players this number too
const int MAX_ENEMIES = 60;
const int MAX_BULLETS = 256;
const float DEAD = -1000.0f;      // a player whose x is below 0 is dead (or not spawned yet)
const float TICK = 1.0f / 60.0f;  // the world runs 60 times a second

struct PlayerState
{
    int id;
    float x, y;
    int character = 0;
};

struct BulletState
{
    float x, y, vx, vy;
};

enum class ChargePhase { Ready, Windup, Dash, Recovery };

const float LANCER_WINDUP = 0.65f;
const float LANCER_DASH_TIME = 0.45f;
const float LANCER_DASH_SPEED = 480.0f;
const float LANCER_RECOVERY = 0.85f;

struct LancerCharge
{
    ChargePhase phase = ChargePhase::Ready;
    float remaining = 0;   // seconds until the next phase
    Point direction{0, 0}; // locked when the lancer takes aim
};

struct EnemyState
{
    float x, y;            // top-left corner (its size depends on its kind)
    int kind = RED_KNIGHT; // see enemies.h
    int health = 0;        // hits it can still take (0 when seeding a world: all of its kind's)
    bool hurt = false;     // a bullet just hit it
    LancerCharge charge{};
    int id = 0;            // which one it is, while one host runs the world (not in the text below)
};

// Everything a client needs to draw a frame, and everything a new host needs to take over.
struct Snapshot
{
    double epoch = 0;   // when this world was created (ms since 1970); older worlds win merges
    int generation = 0; // how many times the world has changed hosts; the newest host wins
    int hostId = 0;     // player id of the host (0 = dedicated server)
    int score = 0;
    int level = 1;      // the level number: 1, 2, 3, ... (it keeps counting when the maps come round again)
    int map = 0;        // which map that level is played on (an index into builtInLevels().levels)
    int coinsLeft = 0;  // coins still to collect before the doors open (0: they're open)
    std::vector<PlayerState> players;
    std::vector<Point> coins;
    std::vector<EnemyState> enemies;
    std::vector<BulletState> bullets;
};

// The whole world as one line of text, like the original server sent:
// "W <epoch> <generation> <hostId> <score> <level> <map> <coinsLeft>
//    <n> id x y ... <n> x y ... <n> x y kind health hurt ... <n> x y vx vy ..."
// Followed by each lancer's charge state, then "C" and one character per player, in order.
std::string encodeSnapshot(const Snapshot &s);
// Reads a line made by encodeSnapshot. Returns false (and leaves `out` alone) on bad input.
bool decodeSnapshot(const std::string &line, Snapshot &out);

class World
{
public:
    // The game always plays builtInLevels(); tests can bring levels of their own.
    explicit World(double epoch, unsigned seed = std::random_device{}(), const LevelSet *levels = nullptr);

    // Continue a world that another host was running (used when the host leaves).
    void seed(const Snapshot &s);

    int addPlayer(); // returns the new player's id, or 0 when the world is full
    void removePlayer(int id);
    bool hasPlayer(int id) const;
    int playerCount() const { return (int)players.size(); }
    void setPlayerPosition(int id, float x, float y);
    void setCharacter(int id, int character);
    void requestFinalLevel(int id);   // the level-one codes: straight to the last map,
    void requestHalfwayLevel(int id); // or to the one halfway there
    void applyPlayerMessage(int id, const std::string &message);
    // `late`: it was fired this many seconds ago, so it has already flown that far (and may have hit)
    void addBullet(float x, float y, float vx, float vy, float late = 0);
    void walkPlayer(int id, float dx, float dy); // a living player walks, stopping at walls
    void claimCoin(int id, float x, float y);    // this player picked up the coin that's here

    void step(float dt); // move everything forward by dt seconds
    Snapshot snapshot(int hostId) const;
    double epoch() const { return epoch_; }
    int number() const { return levelNumber; }

    // Turns this into a guest's guess at how the host's world goes on (see backup.h). It leaves
    // everything only the host can know to the host: where the next coin or bad guy appears, who
    // goes through a door, and when the world starts over. This player's coins are gone when
    // touched, and takenCoins() says which they were; the other players' coins stay.
    void guessFor(int id) { guessing = true, guesser = id; }
    std::vector<Point> takenCoins() { return std::exchange(taken, {}); } // since the last call

    const Level &level() const { return levels_->levels[(size_t)mapIndex]; } // the map being played

private:
    struct Player
    {
        int id;
        Rect rect;
        int character = 0;
    };
    struct Bullet
    {
        Rect rect;
        float vx, vy;
    };
    struct Enemy
    {
        Rect rect;
        int kind;
        int health; // hits it can still take
        float hurt; // seconds it still flashes for
        LancerCharge charge{};
        int id = 0;
    };

    void startLevel(int number, int map); // a fresh level: new coins, no bad guys yet
    void skipFromLevelOne(int id, int map);
    void spawnStartingEnemies();
    void addEnemy(int kind, Point middle);
    bool fly(Bullet &bullet, float dt) const; // false: it left the field or hit a wall
    bool hit(const Bullet &bullet);           // true: it hit a bad guy, and is used up
    void collect(size_t coin);
    void callScouts(Rect captain);
    void advanceCharge(Enemy &lancer, float dt);
    void moveEnemies(float dt);
    bool anyoneAlive() const;
    Point randomCoinSpot();
    EnemySpot randomEnemySpot();

    double epoch_;
    std::mt19937 rng;
    const LevelSet *levels_;
    int score = 0;
    int levelNumber = 1, mapIndex = 0, coinsLeft = 0;
    bool started = false; // has anybody played this level yet (are its first bad guys out)?
    std::vector<Player> players;
    std::vector<Rect> coins;
    std::vector<Enemy> enemies;
    std::vector<Bullet> bullets;
    int lastEnemyId = 0;

    bool guessing = false; // see guessFor
    int guesser = 0;
    std::vector<Point> taken;
};
